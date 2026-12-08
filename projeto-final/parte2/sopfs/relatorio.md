# Relatório SOPFS

## 1. Como o código funciona

- O SOPFS é um sistema de arquivos com alocação contígua
- O programa `teste` chama a biblioteca `libsopfs.c`, que se comunica com o driver do kernel pelo dispositivo `/dev/sopfs`
- O driver organiza os arquivos e acessa o disco informado no carregamento do módulo, por exemplo, `/dev/sdb`

A organização do disco é essa:

| Bloco | Conteúdo |
|---|---|
| 0 | Superbloco, com a identificação do sistema de arquivos |
| 1 e 2 | Diretório, com espaço para até 32 arquivos |
| 3 | Bitmap, que indica quais blocos de dados estão ocupados |
| 4 a 259 | Blocos usados para guardar os dados dos arquivos |

- Cada bloco tem 512 bytes. Como o driver acessa o disco por setores de 512 bytes, o número do bloco também é o número do setor usado na leitura ou escrita

- Formatar: o código zera o diretório e o bitmap e grava a identificação no bloco 0
- Criar arquivo: procura no bitmap uma sequência de 8 blocos livres e consecutivos -> diretório guarda o nome do arquivo -> o bloco inicial e o tamanho dos dados
- Leitura e escrita: o código usa o bloco inicial e a posição dentro do arquivo para encontrar o bloco físico. Como os blocos do arquivo ficam juntos, basta somar ao bloco inicial a quantidade de blocos já percorrida. 
- Remover arquivo: o diretório é liberado e os bits correspondentes voltam a indicar blocos livres. Os dados antigos não são necessariamente apagados -> observei isso fazendo um hexdump

## 2. Como ver os blocos físicos

Confirmar qual é o disco adicional

```bash
lsblk -o NAME,SIZE,TYPE,MOUNTPOINTS
```

Depois de carregar o módulo e criar um arquivo, o log mostra os blocos reservados:

```bash
sudo dmesg | grep sopfs
```

Exemplo: se aparecer que o arquivo ocupa os blocos 4 a 11, esses são os setores do disco onde a reserva do arquivo começa e termina. 
Para ver os bytes de um bloco específico, dá pra usar o `dd` com o número do bloco em `skip`:

```bash
sudo dd if=/dev/sdb bs=512 skip=4 count=1 status=none | hexdump -C
```

Dá para trocar o `4` pelo número do bloco que quer consultar. 

**Para ver o superbloco**, tem que usar o `skip=0`
**Para o diretório**, `skip=1` ou `skip=2`
**Para o bitmap**: `skip=3`

## 3. Como fazer um dump do armazenamento

O SOPFS usa os blocos de 0 a 259. Para salvar essa parte do disco em um arquivo de imagem:

```bash
sudo dd if=/dev/sdb of=sopfs-dump.img bs=512 count=260 status=progress
```

O arquivo vai ter uma cópia uma cópia dos 260 blocos usados pelo SOPFS

Para conferir o conteúdo da imagem, por exemplo, o bloco 3:

```bash
dd if=sopfs-dump.img bs=512 skip=3 count=1 status=none | hexdump -C
```

## 4. Como ler o bitmap

No bitmap, `0` significa livre e `1` significa ocupado
Os 256 primeiros bits representam os blocos de dados: o bit 0 representa o bloco físico 4, o bit 1 representa o bloco 5, e assim por diante até o bloco 259
Cada arquivo ocupa 8 bits, mesmo que o conteúdo escrito seja pequeno, porque a reserva é fixa !

Para ver os bytes do bitmap em hex:

```bash
sudo dd if=/dev/sdb bs=512 skip=3 count=1 status=none | hexdump -C
```

Para listar os números dos blocos físicos que estão marcados como ocupados:

```bash
sudo dd if=/dev/sdb bs=512 skip=3 count=1 status=none | python3 -c 'import sys; m=sys.stdin.buffer.read(32); print("Blocos ocupados:", [4+i for i in range(256) if m[i//8] & (1 << (i%8))])'
```

Por exemplo, se o resultado começar com `[4, 5, 6, 7, 8, 9, 10, 11]`, esses oito blocos estão reservados. Depois de formatar, a lista deve estar vazia. Depois de criar um arquivo, devem aparecer os blocos reservados para ele.
