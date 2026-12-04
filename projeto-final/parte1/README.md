# sopmutex – Mutex no kernel Linux

Módulo do kernel que expõe `/dev/sopmutex` e oferece duas operações via `ioctl()`:
`SOP_MUTEX_LOCK` e `SOP_MUTEX_UNLOCK`. Acompanha os programas de teste `teste`, `teste_unlock`, `teste-duplo-lock` e `teste-kill-dono`.

## Arquivos

| Arquivo | Descricao |
|---|---|
| `sopmutex.c` | Código-fonte do driver |
| `sopmutex.h` | Arquivo de cabeçalho com os códigos das operações |
| `Makefile` | Makefile para compilação do módulo |
| `teste.c` | Código-fonte da aplicação de teste |
| `teste_unlock.c` | Teste de UNLOCK sem adquirir o mutex |
| `teste-duplo-lock.c` | Teste de duas aquisições consecutivas do mutex |
| `teste-kill-dono.c` | Teste do encerramento do proprietário do mutex |
| `respostas.md` | Respostas as questoes e resultados experimentais |

## Requisitos

- Linux (de preferência uma VM; não funciona em macOS/Windows nativos)
- Compilador, make e headers do kernel em uso

Debian/Ubuntu:

    sudo apt update
    sudo apt install build-essential linux-headers-$(uname -r)

Fedora: `sudo dnf install kernel-devel gcc make`
Arch: `sudo pacman -S linux-headers base-devel`

## Compilar

Na pasta do projeto:

    make

Gera `sopmutex.ko` (módulo), `teste` e `teste-kill-dono`.
Para compilar só uma parte: `make modulo`, `make teste` ou `make teste-kill-dono`.

## Carregar o módulo

    sudo insmod sopmutex.ko
    ls -l /dev/sopmutex
    dmesg | tail

O `ls -l` deve mostrar um dispositivo de caracteres (`c`) com major 10.

## Executar os testes

**Exclusão mútua** (três processos concorrentes; cada um fica 5 s na região crítica):

    ./teste & ./teste & ./teste & wait

Esperado: as mensagens "ENTROU" e "SAIU" de cada PID não se intercalam, e o total leva cerca de 15 s.

**Verificação do bloqueio** (estado dos processos):

    ./teste & ./teste & ./teste &
    sleep 1
    ps -C teste -o pid,stat,wchan:32,comm
    wait

Esperado: um processo dormindo em `sleep` (dentro da região crítica) e dois dormindo em `sop_ioctl` (aguardando o mutex).

**UNLOCK sem adquirir o mutex** (execute sem outro processo utilizando o dispositivo):

    ./teste_unlock

Esperado: `ioctl()` retorna `-1`, `errno` fica com `EPERM` e o teste informa que o resultado era esperado. O driver não altera o estado do mutex.

**LOCK duplo** (execute com o módulo carregado e sem outro processo usando o mutex):

    ./teste-duplo-lock

Esperado: o primeiro LOCK é adquirido e o segundo retorna `-1` com `errno == EDEADLK`, pois a tarefa já é proprietária. O teste não libera o mutex; recarregue o módulo antes de outros testes.

**Encerramento do proprietário com `kill -9`** (recarregue o módulo antes do teste para garantir que o mutex esteja livre):

    make teste-kill-dono
    ./teste-kill-dono & p1=$!
    ./teste-kill-dono & p2=$!
    ./teste-kill-dono & p3=$!
    sleep 1
    ps -C teste-kill-dono -o pid,stat,wchan:32,comm

Identifique o PID que imprimiu `ENTROU na regiao critica` (também deverá aparecer em `hrtimer_nanosleep`) e encerre-o:

    kill -9 PID_DO_PROPRIETARIO
    sleep 1
    ps -C teste-kill-dono -o pid,stat,wchan:32,comm

Os outros dois processos deverão continuar aguardando em `sop_ioctl`, pois o proprietário morreu sem liberar o mutex. Encerre-os usando seus PIDs e reinstale o módulo:

    kill -9 PID_DA_ESPERA_1 PID_DA_ESPERA_2
    sudo rmmod sopmutex
    sudo insmod sopmutex.ko

**Informações do dispositivo** (para as questões da seção 8.2):

    ls -l /dev/sopmutex
    cat /proc/devices
    cat /proc/misc

## Reinstalar o módulo

Necessário para restabelecer o estado inicial do mutex (por exemplo, depois do experimento com `kill -9`):

    sudo rmmod sopmutex
    sudo insmod sopmutex.ko

## Remover tudo

    sudo rmmod sopmutex
    make clean