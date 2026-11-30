# Respostas – SOP: Mutex no kernel Linux

## 8.1 Estrutura e registro do driver

1. `module_init(f)` registra `f` como função de inicialização; roda uma vez, no `insmod` (ou no boot, se embutido no kernel). `module_exit(f)` registra a função de limpeza; roda no `rmmod`. Aqui, `sop_init` chama `misc_register()` e `sop_exit` chama `misc_deregister()`.
2. `struct miscdevice` descreve um dispositivo de caracteres do subsistema "misc". Campos usados: `minor` (número minor; `MISC_DYNAMIC_MINOR` pede alocação dinâmica), `name` (nome do nó em `/dev` e da entrada em `/proc/misc`), `fops` (ponteiro para a `file_operations`), `mode` (permissões do nó criado, 0666).
3. `misc_register()` aloca o minor (se dinâmico), insere o dispositivo na lista do subsistema misc e cria o nó `/dev/sopmutex` (via devtmpfs/udev). `misc_deregister()` desfaz tudo isso.
4. `struct file_operations` é a tabela de funções que o VFS chama para operar sobre o arquivo de dispositivo (open, read, write, ioctl...). `owner = THIS_MODULE` incrementa o contador de referências do módulo enquanto o dispositivo está aberto, impedindo `rmmod` com código em uso. `unlocked_ioctl` é o ponteiro para a função chamada em `ioctl()`; "unlocked" porque o kernel não segura mais o antigo Big Kernel Lock, e a sincronização é responsabilidade do driver.
5. Não. O driver (módulo) é carregado no espaço de endereçamento do kernel, único e mapeado em todos os processos (acessível só em modo kernel). Variáveis globais ficam nas seções `.data`/`.bss` do módulo, na memória do kernel. Existe uma única instância, portanto são compartilhadas por todos os processos, e é exatamente isso que permite um mutex global. Por isso o acesso a elas exige sincronização (spinlock).

## 8.2 Identificação dos dispositivos

1. Major identifica o driver/classe do dispositivo; minor identifica a instância dentro do driver. O kernel usa o par (`dev_t`) para encontrar o driver responsável.
2. Saída típica: crw-rw-rw- 1 root root 10, 264 nov 30 19:45 /dev/sopmutex. O `c` indica dispositivo de **caracteres** (acesso como fluxo, sem buffer de bloco). Major 10 = subsistema misc. Dispositivos orientados a caracteres. Transferências de dados byte a byte, sequencial

3. `MISC_DYNAMIC_MINOR` (255) pede ao kernel para escolher um minor livre. O major não é especificado porque todos os dispositivos misc compartilham o major fixo 10 (`MISC_MAJOR`); o subsistema misc é quem está registrado como driver de caracteres.

264 minor 1

4. `/proc/devices` lista `10 misc` (major → driver). `/proc/misc` lista `<minor> sopmutex` (minor → dispositivo dentro do misc). Juntos: major 10 leva ao driver misc, e o minor leva ao `sopmutex`.

5. O minor pode mudar (alocação dinâmica pega o primeiro livre naquele momento); o major continua 10. Não há garantia de manter o minor. Para garantir, seria preciso um minor fixo (`.minor = N`), com risco de colisão.

264

6. `open()` resolve o caminho no VFS até o inode do nó em `/dev`, que guarda `i_rdev` (major/minor) e `f_op = def_chr_fops`. `chrdev_open()` usa o major para achar o `cdev` do misc e instala `misc_fops`. `misc_open()` percorre a lista de dispositivos misc procurando o minor, troca `filp->f_op` pela `sop_fops` do nosso driver e passa a chamar as operações dele.

O arquivo /dev/sopmutex guarda o major (10) e o minor (264) do dispositivo. Quando a aplicação chama open(), o kernel usa o major para descobrir qual driver é responsável, no caso o subsistema misc. Esse subsistema usa o minor para procurar, entre os dispositivos que registrou, aquele que tem o número 264, o sopmutex. Ao encontrá-lo, o kernel associa o arquivo aberto à file_operations do driver (sop_fops), e as chamadas seguintes, como ioctl(), passam a executar as funções do nosso driver.


## 8.3 Interface aplicação–driver

1. `ioctl()` envia comandos de controle específicos de um dispositivo, que não se encaixam no modelo de fluxo de bytes. LOCK/UNLOCK são operações de controle, sem dados a transferir; `read()`/`write()` teriam semântica artificial (e `read()`/`write()` implicam transferência de dados).
2. `_IO(type, nr)` monta o código do comando sem transferência de dados. `type` ('M') é um "número mágico" que identifica o driver/grupo; `nr` (1) é o número sequencial do comando. O valor segue o formato `dir(2 bits) | size(14) | type(8) | nr(8)`: com dir=0, size=0, 'M'=0x4D: **`SOP_MUTEX_LOCK` = 0x4D01 = 19713** e **`SOP_MUTEX_UNLOCK` = 0x4D02 = 19714**.
3. `_IOR` (driver → usuário, leitura), `_IOW` (usuário → driver, escrita), `_IOWR` (ambos); recebem também o tipo do argumento, cujo `sizeof` entra no código. Exemplo: `_IOW('M', 3, int)` para configurar um parâmetro; `_IOR('M', 4, struct stats)` para ler estatísticas; `_IOWR` para requisição/resposta numa única chamada.
4. `ioctl(fd, cmd)` → wrapper da libc → instrução `syscall` → `SYSCALL_DEFINE3(ioctl, ...)` → `fdget(fd)` obtém a `struct file` → `security_file_ioctl()` → `do_vfs_ioctl()` (trata comandos genéricos) → `vfs_ioctl()` → `filp->f_op->unlocked_ioctl` = `sop_ioctl()` → `sop_lock()`. Estruturas: tabela de descritores, `struct file`, `struct inode`, `file_operations`.
5. Em **contexto de processo**, no modo kernel, em nome do processo chamador, usando a pilha de kernel dele. Não há tarefa independente: é o próprio processo que passou ao modo kernel pela syscall.
6. `current` é um ponteiro (macro) para a `struct task_struct` da tarefa que está executando na CPU. Como o driver roda em contexto de processo, `current` é a tarefa que fez a chamada; assim ele identifica o proprietário do mutex.
7. A aplicação vê `ioctl()` retornar `-1` e `errno` = `EPERM` (1) ou `EDEADLK` (35 em x86/ARM Linux). O driver retorna o valor negativo; a camada de syscall o converte nessa convenção.

## 8.4 Filas de espera e escalonamento

1. Define e inicializa estaticamente um `wait_queue_head_t`: contém um `spinlock_t lock` (protege a lista) e uma lista encadeada `head` de entradas `wait_queue_entry` (cada uma com a tarefa, a função de despertar e flags). É a lista das tarefas dormindo à espera da condição.
2. A macro: se a condição `!ocupado` já é verdadeira, retorna 0 imediatamente, sem dormir. Se é falsa, enfileira a tarefa na `fila_espera`, marca-a `TASK_INTERRUPTIBLE` e chama `schedule()`; a cada despertar reavalia a condição. Retorna 0 quando a condição fica verdadeira, ou `-ERESTARTSYS` se chegar um sinal.
3. `READ_ONCE()` obriga o compilador a fazer uma leitura real e única da variável a cada avaliação, evitando que ele a coloque em registrador e a reutilize (o laço de espera nunca enxergaria a mudança feita por outra CPU). Também evita leituras "rasgadas".
4. Estado `TASK_INTERRUPTIBLE` (`S` no `ps`). Não disputa a CPU: está fora das filas de execução do escalonador, e não consome CPU.
5. A macro marca a tarefa como não executável e chama `schedule()`, que escolhe outra tarefa para rodar. Esse é o mecanismo de suspensão: troca de contexto. Sem espera ocupada.
6. Acorda as tarefas da fila marcadas como interrompíveis: muda o estado para `TASK_RUNNING` e as recoloca na fila de execução. Como `wait_event_interruptible` usa entradas **não exclusivas**, **todas** as tarefas na fila são despertadas (efeito "thundering herd"). Apenas uma ganha o mutex; as outras voltam a dormir.
7. `TASK_INTERRUPTIBLE` → `TASK_RUNNING` (pronta). Não implica execução imediata: ela vai para a fila de prontos e executa quando o escalonador a escolher.
8. Continua executando **código do driver**: retoma dentro da macro `wait_event_interruptible`, logo após o `schedule()`, reavalia a condição, retorna a `sop_lock()` e volta ao laço `for`. Só retorna à aplicação quando `sop_lock()` retornar.
9. Não. A fila de espera é uma lista de tarefas aguardando um evento específico; a *runqueue* do escalonador (por CPU) contém só tarefas prontas (`TASK_RUNNING`). O despertar move a tarefa da primeira para a segunda.
10. O sinal acorda a tarefa; `wait_event_interruptible` retorna `-ERESTARTSYS` e o driver o repassa sem ter adquirido o mutex (sem alterar o estado). O kernel então ou reinicia a syscall automaticamente (se o handler foi instalado com `SA_RESTART`) ou devolve `-1`/`EINTR` à aplicação. Um sinal fatal (SIGKILL) encerra o processo.

## 8.5 Concorrência e exclusão mútua

1. A variável booleana `ocupado` (estado), o ponteiro `proprietario` (`struct task_struct *`), a fila `fila_espera` (`wait_queue_head_t`) e o spinlock `trava_estado`.
2. Garante a atomicidade das operações sobre `ocupado`/`proprietario` em SMP (e com preempção). Sem ele: duas tarefas em CPUs diferentes leem `ocupado == false` ao mesmo tempo, ambas o marcam como true e ambas entram na região crítica.
3. Spinlock faz espera ocupada e não pode ser mantido ao dormir: a tarefa sairia da CPU com a trava, e outra tarefa que tentasse pegá-la giraria para sempre (deadlock, potencialmente na mesma CPU). Além disso, `schedule()` em contexto atômico é um bug (`scheduling while atomic`).
4. A região crítica da aplicação dura 5 s: o spinlock manteria outras CPUs girando todo esse tempo, e bloquearia o próprio uso do `UNLOCK`. O spinlock protege apenas as **estruturas internas** do driver, por intervalos de nanossegundos; o mutex protege o **recurso lógico da aplicação** (a região crítica), por tempo arbitrário.
5. Porque acordar não garante a posse: entre o `wake_up` e a tarefa voltar a rodar, outra tarefa pode ter pegado o mutex (ou foram acordadas várias). Ao acordar, a tarefa precisa reexecutar a verificação sob o spinlock; só adquire se `ocupado` ainda for false.
6. Não. Todas são acordadas e a vencedora é a que obtiver o spinlock e achar o mutex livre primeiro, o que depende do escalonador. Não há política FIFO (o enunciado a dispensa).
7. O mutex fica preso: `ocupado` continua true com `proprietario` apontando para uma tarefa que não existe mais (ponteiro pendente), e os demais bloqueiam indefinidamente. A implementação atual não prevê recuperação. Seria preciso um `.release` em `file_operations` (chamado quando o último descritor é fechado, inclusive na morte do processo) para liberar o mutex se o dono for o processo que está fechando. Observação: comparar o ponteiro `proprietario` após a tarefa morrer é arriscado (o endereço pode ser reaproveitado por outra tarefa).

## 8.6 Verificação experimental

1. `STAT`: estado da tarefa. `S` = sleeping interruptível; `R` = executando/pronta; `D` = sleep ininterruptível; `Z` = zumbi; `T` = parada. `WCHAN`: função do kernel onde a tarefa está dormindo. Esperado: o processo na região crítica está dormindo em `sleep()` (STAT `S`, WCHAN algo como `hrtimer_nanosleep`/`do_nanosleep`); os outros dois dormem em `sop_ioctl` (a espera está inlinada; STAT `S`) — **cole a sua saída**.
2. Esperado: o segundo `ioctl(LOCK)` retorna `-1` com `errno = EDEADLK` ("Resource deadlock avoided"), sem bloquear. A tarefa já é a proprietária.
3. Esperado: `ioctl(UNLOCK)` retorna `-1` com `errno = EPERM` ("Operation not permitted"): a tarefa não é dona (ou o mutex está livre).
4. Esperado: o dono morre sem liberar; `ocupado` fica true. Os outros dois ficam bloqueados indefinidamente (`ps` mostra `S` em `sop_ioctl`), pois nenhum `wake_up` ocorre. Confirma a resposta 8.5.7. Para restabelecer: `kill` nos restantes, `rmmod sopmutex && insmod sopmutex.ko`.

## Como compilar e executar

    make
    sudo insmod sopmutex.ko
    ls -l /dev/sopmutex
    ./teste & ./teste & ./teste & wait
    ./teste & ./teste & ./teste &
    sleep 1; ps -C teste -o pid,stat,wchan:32,comm; wait
    sudo rmmod sopmutex
