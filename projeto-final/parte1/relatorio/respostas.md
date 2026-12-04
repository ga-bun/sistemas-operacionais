# Relatório: implementação de uma primitiva de sincronização no kernel Linux
Gabriele de Carvalho

# Respostas as questoes

## 8.1 Estrutura e registro do driver

### 1. Qual é a finalidade das macros module_init() e module_exit()? Em que momentos as funções associadas a essas macros são executadas?

- **module_init()**: registra a função que deve ser executada quando o modulo for carregado e é chamada pelo **insmod**
    - **sop_init()** chama **misc_register()**
- **module_exit()**: registra a funcao executada quando o modulo for removido por **rmmod**
    - **sop_exit()** chama **misc_deregister()**

### 2. Qual é a finalidade da estrutura struct miscdevice? Explique cada um dos campos utilizados na implementação do driver.
- **struct miscdevice** representa um dispositivo do subsistema "misc".
- Campos:
    - **minor**: uma instância específica dentro do subsistema, ou seja, número que identifica o driver
    - **name**: nome do dispositivo, usado em **/dev/sopmutex** e em **/proc/misc**
    - **fops**: ponteiro para file operations
    - **mode**: permissões

### 3. Qual é a finalidade das funções misc_register() e misc_deregister()?
- **misc_register()**: registra o dispositivo no subsistema misc, solicita o minor dinamico e faz com que o dispositivo esteja disponivel no sistema. O nome **sopmutex** produz o caminho **/dev/sopmutex**
- **misc_deregister()**: remove o dispositivo do subsistema e impede novas chamadas antes da remocao do módulo

### 4. Qual é a finalidade da estrutura struct file_operations? Explique os campos owner e unlocked_ioctl utilizados na implementação.
- **struct file_operations**: relaciona operações sobre o arquivo à funções implementadas pelo driver
- Campos:
    - **owner = THIS_MODULE**: impede a remoção do modulo enquanto o dispositivo está em uso
    - **unlocked_ioctl = sop_ioctl**: associa a chamada **ioctl()** do usuário a **sop_ioctl()**

### 5. O driver possui um espaço de endereçamento próprio, assim como um processo? Em que região de memória ficam armazenadas suas variáveis globais? Essas variáveis são compartilhadas entre os processos que utilizam o driver?
- O módulo executa no espaço de kernel, não no espaço de endereço de um processo. As variáveis globais ficam nas sessões de dados do módulo carregado na memória do kernel
- Existe só uma cópia dessas variáveis. Os processos que utilizam o driver compartilham **ocupado**, **proprietario** e **fila_espera**, por isso o spinlock protege o acesso concorrente a essas estruturas

## 8.2 Identificacao dos dispositivos
Nota: Fiquei responsável esse tópico e apresentei no dia 30 de novembro de 2026.

### 1. O que são os números major e minor associados a um dispositivo no Linux? Qual é a finalidade de cada um desses números?
- O numero major identifica o driver ou o subsistema responsavel pelo dispositivo. O minor identifica uma instancia ou dispositivo dentro daquele major. Os dois formam o par **major/minor**, armazenado em **dev_t**

### 2. Execute o comando: `ls -l /dev/sopmutex` Identifique os números major e minor associados ao dispositivo. O que significa o caractere capresentado no início da linha?

O comando e o resultado obtido foram:

```sh
ls -l /dev/sopmutex
```

![Listagem do dispositivo sopmutex](../capturas/ls%20-l%20dev%20sopmutex.png)

A linha apresenta um dispositivo de caracteres:

```text
crw-rw-rw- 1 root root 10, 264 ... /dev/sopmutex
```

- `c`: dispositivo de caracteres.
- `10`: major do subsistema misc.
- `264`: minor dinamico atribuido ao `sopmutex`.

### 3. Qual é o significado da constante MISC_DYNAMIC_MINOR utilizada na declaração da estrutura miscdevice? Por que não foi necessário especificar o número major nessa estrutura?
- **MISC_DYNAMIC_MINOR**: solicita ao kernel que escolha um minor livre em tempo de carregamento do modulo
- Nao foi necessario indicar o major na estrutura porque os dispositivos misc compartilham o major fixo `10`. O subsistema misc seleciona um minor livre e registra o dispositivo nessa faixa.

### 4. Execute os comandos: `cat /proc/devices` `cat /proc/misc` identifique as entradas relacionadas ao dispositivo implementado e explique a relação entre as informações apresentadas nesses dois arquivos.

Os comandos e suas saidas obtidas foram:

```sh
cat /proc/devices
cat /proc/misc
```

![Lista de dispositivos de caracteres](../capturas/cat%20proc%20devices%201.png)

![Lista de dispositivos de bloco](../capturas/cat%20proc%20devices%202.png)

![Lista de dispositivos misc](../capturas/cat%20proc%20misc.png)

- **/proc/devices** relaciona o major **10** ao nome **misc**. 
- **/proc/misc** relaciona o minor **264** ao nome **sopmutex**
- Juntos, os dois arquivos mostram que o dispositivo utiliza major 10 e minor 264

### 5. Remova e reinstale o módulo utilizando os comandos rmmod e insmod. Verifique se os números major e minor permaneceram os mesmos. Existe garantia de que esses números serão mantidos?

- No experimento, o minor continuou o mesmo mas quando remove o modulo com **rmmod** e carrega novamente com **insmod**, o minor pode sim mudar. A alocação dinâmica procura o primeiro minor livre naquele momento; não tem garantia de que o mesmo numero sera mantido
- O major continou o msemo 10, pois todos os dispositivos registrados pelo subsistema misc compartilham o major fixo 10

### 6. Quando uma aplicação executa: `fd = open("/dev/sopmutex", O_RDWR)` como o kernel utiliza os números major e minor para localizar as operações associadas ao dispositivo?

A chamada:

```c
fd = open("/dev/sopmutex", O_RDWR);
```

faz o VFS localizar o inode associado ao no **/dev/sopmutex**. O inode contem o par major/minor.

- O kernel usa o major 10 para encontrar o subsistema misc
- Em seguida, o subsistema usa o minor 264 para localizar o registro de **sopmutex**
- Depois disso, as chamadas sobre **fd** passam pelas funcoes presentes em **sop_fops**, incluindo **sop_ioctl**

## 8.3 Interface entre aplicacao e driver

### 1. Qual é a finalidade da chamada de sistema ioctl()? Por que essa chamada foi utilizada na implementação do driver em vez das chamadas read() e write()?

- **ioctl()** permite enviar comandos de controle a um dispositivo sem interpretar os dados como leitura ou escrita simples

- **LOCK e UNLOCK** são ações sobre o estado interno do dispositivo, e não transferencia de dados. Por isso, **read()** e **write()** não são apropriados, pois exigiriam uma semantica artificial para esses comandos

### 8.3.2 Considere a seguinte definição: `#define SOP_MUTEX_LOCK _IO(’M’, 1)` Qual é a finalidade da macro _IO()? O que representam seus dois parâmetros? Determine o valor numérico gerado por essa macro.
- **_IO('M', 1)** cria um comando que não tem dado de entrada nem de saida
- **'M'** é o número mágico do grupo de comandos
- **1** e o numero do comando
- A direção e o tamanho da transferência é zero

Com **'M'** igual a **0x4D**, os valores numericos são:

- `SOP_MUTEX_LOCK`: `0x4D01`, ou `19713`;
- `SOP_MUTEX_UNLOCK`: `0x4D02`, ou `19714`.

### 3. Pesquise a finalidade das macros _IOR(), _IOW() e _IOWR(). Em que situações essas macros poderiam ser utilizadas?

- `_IOR()` indica que o driver copia dados do kernel para o usuario.
- `_IOW()` indica que o usuario fornece dados ao driver.
- `_IOWR()` indica uma transferencia em ambos os sentidos.

Elas recebem o tipo do dado como argumento adicional, pois o tamanho desse tipo participa da montagem do comando. Exemplos: `_IOW('M', 3, int)` configura um inteiro e `_IOR('M', 4, struct resultado)` recupera dados do driver

### 4. Descreva a sequência de operações que ocorre desde a execução da instrução: `ioctl(fd, SOP_MUTEX_LOCK);` até a execução da função responsável pela aquisição do mutex no driver. Identifique as estruturas de dados e as funções envolvidas nesse procedimento.

A sequência da apliação até o driver é:

1. `ioctl(fd, SOP_MUTEX_LOCK)` chama o wrapper da biblioteca C
2. A biblioteca executa a syscall `ioctl`
3. O kernel consulta a tabela de descritores e obtém a `struct file` correspondente a `fd`
4. A tabela `filp->f_op` aponta para `sop_fops`
5. `unlocked_ioctl` direciona a chamada para `sop_ioctl()`
6. `sop_ioctl()` compara o código com `SOP_MUTEX_LOCK`
7. `sop_lock()` verifica o estado protegido pelo spinlock e tenta adquirir o mutex

### 5. Em que contexto é executada a função do driver associada à chamada de sistema ioctl()? Existe uma tarefa independente responsável pela execução dessa função?

- **sop_ioctl()** é executada no contexto de processo da tarefa que chamou a syscall
- O kernel troca temporariamente a execução da tarefa para modo privilegiado e usa a pilha de kernel associada ao seu contexto
- Não existe uma thread independente criada pelo driver para executar o **ioctl**

### 6. Qual é a finalidade da referência current utilizada no código do driver? Qual estrutura de dados do kernel é referenciada por current? Como essa referência permite identificar a tarefa que solicitou uma operação?
- A referÇencia **current** aponta para a **struct task_struct** da tarefa que está atualmente executando no processador
- Como **sop_ioctl()** roda em nome da tarefa chamadora, **current** permite ao driver reconhecer o proprietário. No caso de LOCK, **proprietario = current**; no UNLOCK, o valor de **current** é comparado com **proprietario**

### 7. Quando o driver retorna os valores -EPERM ou -EDEADLK, quais valores são observados pela aplicação no retorno de ioctl() e na variável errno?

- O driver retorna um código negativo. A camada de syscall transforma esse resultado em **-1** para a aplicação, e a biblioteca coloca o codigo positivo correspondente em **errno**

- `-EPERM` aparece como retorno `-1` e `errno == EPERM`;
- `-EDEADLK` aparece como retorno `-1` e `errno == EDEADLK`.

## 8.4 Filas de espera e escalonamento

### 1. 1. Qual é a finalidade da declaração: `static DECLARE_WAIT_QUEUE_HEAD(fila_espera);` Identifique a estrutura de dados criada por essa declaração e descreva seus principais campos.

```c
static DECLARE_WAIT_QUEUE_HEAD(fila_espera);
```

declara e inicializa um `wait_queue_head_t`.

Sua estrutura principal contem uma lista encadeada de entradas em espera e um spinlock interno que protege essa lista. Cada entrada identifica uma tarefa aguardando um evento

### 2. Explique o funcionamento da instrução: `ret = wait_event_interruptible(fila_espera, !READ_ONCE(ocupado));` Descreva o comportamento da tarefa quando a condição especificada é verdadeira e quando é falsa.

```c
ret = wait_event_interruptible(
	fila_espera, !READ_ONCE(ocupado));
```

- Se **ocupado** ja estiver falso, a condição é verdadeira e a tarefa continua imediatamente
- Se **ocupado** estiver verdadeiro, a tarefa entra na fila, muda para estado interruptivel e o escalonador suspende sua execução
- Cada despertar faz o kernel reavaliar **!ocupado**
- Se a condicao ficar verdadeira, a macro retorna zero
- Se houver um sinal, ela retorna um codigo negativo, como **-ERESTARTSYS**

### 3. Qual é a finalidade da macro READ_ONCE() utilizada na avaliação da condição de espera?

- **READ_ONCE()** impede que o compilador reutilize indevidamente o valor anterior da variável em registradores, garante uma leitura efetiva da memória compartilhada em cada avaliação da condição

### 4. Qual é o estado de uma tarefa enquanto permanece bloqueada por wait_event_interruptible()? Essa tarefa continua disputando o uso da CPU?

- Enquanto aguarda, a tarefa fica em estado **TASK_INTERRUPTIBLE**
- Ela não permanece disputando CPU e fica fora da fila de tarefas executaveis
- No **ps**, esse estado e normalmente representado por **S**.

### 5.  Qual é a relação entre a função wait_event_interruptible() e o escalonador do kernel Linux? Identifique o mecanismo utilizado para suspender a execução da tarefa.
- **wait_event_interruptible()** utiliza a fila de espera e o escalonador para suspender a tarefa. Quando encontra  uma condição falsa, chama internamente o mecanismo de suspensao que leva a **schedule()**, permitindo que outra tarefa execute -> isso evita espera ocupada

### 6. Qual é a finalidade da função: `wake_up_interruptible(&fila_espera);` Considerando a implementação utilizada, quantas tarefas poderão ser despertadas por essa operação?

A chamada:

```c
wake_up_interruptible(&fila_espera);
```

muda as entradas interruptiveis da fila para o estado executavel. Neste **wait_event_interruptible()** não foram marcadas como exclusivas, portanto todas as tarefas presentes podem ser acordadas

A variavel **ocupado** continua impedindo a excluão entre elas: apenas uma tarefa consegue adquiri-lo ao retornar ao laço

### 7.Quais mudanças de estado ocorrem em uma tarefa quando ela é despertada? O despertar implica que a tarefa será imediatamente executada pela CPU?
- Uma tarefa acordada passa de **TASK_INTERRUPTIBLE** para **TASK_RUNNING** e entra na fila de execucao do escalonador
- Isso não significa execução imediata. Ela vai ser escolhida pela próxima decisão de escalonamento

### 8. Quando uma tarefa bloqueada é despertada e volta a executar, ela retorna diretamente à aplicação ou continua executando o código do driver? Identifique o ponto em que sua execução é retomada.
- A tarefa continua no código do driver. Retorna do ponto suspenso dentro de **wait_event_interruptible()**, reavalia a condição, retorna para **sop_lock()** e executa novamente o laço
- Só depois que **sop_lock()** retornar com sucesso ou erro a tarefa executara novamente em nivel de aplicação

### 9. A fila de espera do driver corresponde à mesma estrutura de dados utilizada pelo escalonador para manter as tarefas aptas a executar? Justifique.
- Não, a fila de espera do driver e uma estrutura usada para associar tarefas a um evento. Ela não é a mesma que a runqueue do escalonador
- Ao acordar, o processo sai da fila de espera e entra na fila de tarefas prontas. Não existe garantia de FIFO nem de execução imediata

### 10. O que poderá ocorrer caso uma tarefa bloqueada em wait_event_interruptible() receba um sinal? Como essa situação é tratada pelo driver?
- Um sinal pode interromper a espera. Nesse caso, **wait_event_interruptible()** retorna **-ERESTARTSYS** ou **-EINTR**, e **sop_lock()** repassa o erro sem adquirir o mutex 
- Um sinal com tratamento pelo usuário pode gerar retorno de erro para a aplicação. Um sinal fatal, como **SIGKILL** encerra o processo diretamente

## 8.5 Concorrencia e exclusao mutua

### 1. Quais estruturas de dados foram utilizadas para representar o mutex no kernel?

O mutex e representado por:

- `ocupado`: indica se esta livre ou ocupado;
- `proprietario`: identifica a tarefa dona;
- `fila_espera`: registra os processos bloqueados;
- `trava_estado`: garante acesso atomico as variaveis internas.

### 2. Qual é a finalidade do spinlock utilizado na implementação? Apresente uma situação de condição de corrida que poderia ocorrer na ausência desse mecanismo.

- O spinlock protege **ocupado** e **proprietario** contra acesso simultâneo de tarefas em CPUs diferentes
- Sem o spinlock, duas CPUs poderiam ler **ocupado == false** ao mesmo tempo e atribuir **ocupado = true**. Ambas acreditariam ser proprietarias e entrariam na regiao critica

### 3.Por que o spinlock deve ser liberado antes de uma tarefa ser bloqueada?
- O spinlock deve ser liberado antes de **wait_event_interruptible()**, porque o driver pode chamar o escalonador e tirar a tarefa da CPU. Manter o spinlock enquanto a tarefa dorme poderia causar:

- espera inutil por outra CPU
- deadlock se outra tarefa prcisar da mesma trava
- erro de contexto atomico ao chamar **schedule()**

### 4.Por que o spinlock não permanece adquirido durante a execução da região crítica da aplicação? Qual é a diferença entre o recurso protegido pelo spinlock e o recurso protegido pelo mutex implementado?

- O spinlock protege apenas os campos internos do driver por periodos muito curtos. Ele não pode ser mantido pelos cinco segundos da região critica da aplicação
- O mutex implementado protege o recurso compartilhado entre os processos, a regiao crítica. Por isso, o spinlock e liberado logo apos alterar ou consultar o estado do mutex.

### 5. Por que existe um laço de repetição na implementação da operação LOCK? O despertar de uma tarefa garante que ela tenha adquirido o mutex? Justifique.
- O laço existe porque acordar uma tarefa não garante que ela adquira o mutex. Outras tarefas podem acordar ao mesmo tempo, e uma delas pode marcar **ocupado = true** antes
- Ao despertar, a tarefa deve reavaliar a condição sob o spinlock e repetir o LOCK ate a adquirição ser efetiva

### 6.A implementação garante que as tarefas adquiram o mutex na ordem em que solicitaram sua aquisição? Justifique.
- A implementação não garante FIFO. Todas as tarefas podem ser despertadas e o escalonador decide qual sera executada primeiro.
- O primeiro processo capaz de adquirir o mutex pode não ser o primeiro que chamou LOCK

### 7. O que ocorre caso um processo seja encerrado enquanto possui o mutex? A implementação atual prevê algum mecanismo de recuperação?

- Se o processo proprietário for encerrado, a atual implementação não libera o mutex. **ocupado** continua verdadeiro e o proprietário aponta para uma tarefa encerrada
- As demais tarefas permanecem bloqueadas indefinidamente, pois não ocorre UNLOCK nem aviso de liberdade. O modulo não implementa uma callback **release** em **file_operations** para recuperar o mutex quando o descritor deixa de existir

## 8.6 Verificacao experimental

### 1. Execute três instâncias da aplicação de teste concorrentemente e utilize o comando: `ps -C teste -o pid,stat,wchan:32,comm` Explique o significado dos campos STAT e WCHAN. Identifique a tarefa que se encontra na região crítica e as tarefas que aguardam a aquisição do mutex


A captura abaixo mostra o estado dos processos durante o teste com três instâncias:

```sh
./teste & ./teste & ./teste &
sleep 1
ps -C teste -o pid,stat,wchan:32,comm
wait
```

![Observacao dos processos durante a espera](../capturas/teste-teste-sleep.png)

Os tres PIDs observados sao `1662`, `1663` e `1664`. Os PIDs e seus estados sao:

- `1662`: estado `S`, dormindo em `hrtimer_nanosleep`; esta dentro da regiao critica.
- `1663`: estado `S`, dormindo em `sop_ioctl`; aguarda a liberacao do mutex.
- `1664`: estado `S`, dormindo em `sop_ioctl`; aguarda a liberacao do mutex.

A segunda captura mostra o mesmo teste em outro instante:

![Execucao das tres instancias](../capturas/teste-teste-wait.png)

O significado de `STAT`:

- `S`: estado de espera interruptivel;
- `R`: executando ou pronto;
- `D`: espera ininterruptivel;
- `Z`: processo zumbi.

`WCHAN` indica a funcao em que a tarefa esta aguardando. `hrtimer_nanosleep` representa a espera do `sleep()` na regiao critica. `sop_ioctl` representa a espera dentro da implementacao do LOCK.

### 2. Modifique a aplicação de teste para solicitar duas vezes consecutivas a aquisição do mutex, sem realizar sua liberação. Observe e explique o resultado.


Foram iniciadas duas chamadas de LOCK consecutivas sem UNLOCK entre elas:

```c
ioctl(fd, SOP_MUTEX_LOCK);
ioctl(fd, SOP_MUTEX_LOCK);
```

Na segunda chamada, `ocupado` esta verdadeiro e `proprietario == current`. `sop_lock()` retorna `-EDEADLK`.

A aplicacao observa retorno `-1` e `errno == EDEADLK`. A tarefa nao retorna a sair da aplicacao com sucesso nem entra novamente na regiao critica.

### 3.Modifique a aplicação de teste para tentar liberar o mutex sem tê-lo adquirido. Observe e explique o resultado.

Para testar o UNLOCK sem propriedade, o processo tenta liberar o mutex antes de adquiri-lo ou sem ser o proprietario.

`sop_unlock()` verifica `ocupado` e compara `proprietario` com `current`. Como a tarefa nao e proprietaria, retorna `-EPERM`.

A aplicacao observa retorno `-1` e `errno == EPERM`. O estado do mutex nao e alterado.

### 4. Execute três instâncias da aplicação de teste concorrentemente. Encerre, utilizando o comando kill -9, o processo que possui o mutex. Observe o comportamento dos demais processos e explique o resultado. Ao final do experimento, encerre os processos restantes, remova e reinstale o módulo para restabelecer o estado inicial do mutex.

Usando `kill -9` no processo que esta em `hrtimer_nanosleep`, o processo proprietario termina sem executar o UNLOCK.

O estado interno permanece:

```text
ocupado = true
proprietario = ponteiro para a tarefa encerrada
```

Os processos bloqueados continuam em `TASK_INTERRUPTIBLE` aguardando `fila_espera`. Como nao existe wakeup nem mecanismo de recuperacao, eles nao conseguem adquirir o mutex.

Ao final do experimento, os processos restantes devem ser encerrados e o modulo deve ser removido e carregado novamente:

```sh
sudo rmmod sopmutex
sudo insmod sopmutex.ko
```

## 5. Registros das capturas

As imagens obtidas na verificacao encontram-se na pasta [`capturas`](../capturas):

- [Listagem de `/dev/sopmutex`](../capturas/ls%20-l%20dev%20sopmutex.png)
- [Lista `/proc/devices`, parte 1](../capturas/cat%20proc%20devices%201.png)
- [Lista `/proc/devices`, parte 2](../capturas/cat%20proc%20devices%202.png)
- [Lista `/proc/misc`](../capturas/cat%20proc%20misc.png)
- [Teste com tres processos e `sleep`](../capturas/teste-teste-sleep.png)
- [Teste com tres processos e `wait`](../capturas/teste-teste-wait.png)