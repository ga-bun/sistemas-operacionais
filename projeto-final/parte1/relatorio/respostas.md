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

