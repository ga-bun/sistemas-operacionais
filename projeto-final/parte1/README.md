# sopmutex – Mutex no kernel Linux

Módulo do kernel que expõe `/dev/sopmutex` e oferece duas operações via `ioctl()`:
`SOP_MUTEX_LOCK` e `SOP_MUTEX_UNLOCK`. Acompanha um programa de teste (`teste`).

## Arquivos

| Arquivo | Descrição |
|---|---|
| `sopmutex.c` | Código-fonte do driver |
| `sopmutex.h` | Cabeçalho com os códigos das operações (compartilhado com a aplicação) |
| `teste.c` | Aplicação de teste |
| `Makefile` | Compila o módulo e o programa de teste |
| `respostas.md` | Respostas às questões do enunciado |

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

Gera `sopmutex.ko` (módulo) e `teste` (aplicação).
Para compilar só uma parte: `make modulo` ou `make teste`.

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

## Problemas comuns

- **`missing separator` no make**: o Makefile exige TAB (e não espaços) no início das linhas de comando.
- **`/lib/modules/.../build: No such file or directory`**: headers do kernel ausentes ou de versão diferente do kernel em uso (`uname -r`). Instale-os conforme os requisitos.
- **`Key was rejected by service` no insmod**: o Secure Boot bloqueia módulos não assinados. Desative-o ou use uma VM.
- **`open: No such file or directory` no `teste`**: o módulo não está carregado.
- **`open: Permission denied`**: o dispositivo é criado com modo 0666; se ainda assim falhar, rode o teste com `sudo`.
- **Processos presos após `kill -9` no dono do mutex**: comportamento esperado (o driver não tem recuperação). Encerre-os com `kill` e recarregue o módulo.
