# SOPFS - Alocação Contígua

## Preparar a VM
1. Com a VM desligada, adicione um disco VDI pequeno (ex.: 10 MB) no VirtualBox.
2. `lsblk` e confirme qual e o disco novo. A formatacao apaga o inicio dele.
3. `sudo apt install build-essential linux-headers-$(uname -r)`

## Compilar e carregar
    make
    sudo insmod sopfs.ko disk=/dev/sdb

## Testar
    ./teste formatar
    ./teste escrever a.txt "arquivo A"
    ./teste escrever b.txt "arquivo B"
    ./teste escrever c.txt "arquivo C"
    ./teste ler b.txt
    ./teste remover b.txt
    ./teste escrever d.txt "arquivo D"
    sudo dmesg | grep sopfs      # d.txt reutiliza os blocos de b.txt

## Persistencia

    ./teste formatar
    ./teste escrever a.txt "arquivo persistente"
    ./teste ler a.txt

Encerre o módulo 
    sudo rmmod sopfs

Reiniciar a VM
    sudo reboot

Recarregar o módulo (no format)
    sudo insmod sopfs.ko disk=/dev/sdb

Ler teste
./teste ler a.txt

## Algoritmos (Maziero, cap. 24)
- Contigua: bi = b0 + i div B; oi = i mod B (funcao file_rw)
- Diretorio: nome, bloco inicial, bytes, blocos
- Espaco livre: mapa de bits; alocacao first-fit (alloc_blocks)

## Simplificacoes e limitacoes
- Blocos de 512 bytes (igual ao setor), 32 arquivos, nome de ate 19 caracteres
- Reserva fixa de 8 blocos (4 KB): nao precisa mover arquivos, mas ha desperdicio
- Sem diretorios, cache, permissoes por arquivo ou recuperacao de falhas
- Sem lseek e sem truncar: reescrever com texto menor mantem o final antigo
