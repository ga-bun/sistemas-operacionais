# Apresentação do Trabalho — SOPFS, Modalidade A

## 1. Dinâmica da apresentação

Tempo sugerido: cerca de 10 minutos.

| Integrante | Responsabilidade | Tempo |
|---|---|---:|
| 1 | Arquitetura geral e organização do disco | 2 minutos |
| 2 | Primitivas de bloco, alocação e mapa de bits | 3 minutos |
| 3 | Interface com o usuário e operações de arquivo | 2 minutos |
| 4 | Demonstração prática e teste de persistência | 3 minutos |

Todos os integrantes devem conhecer o fluxo completo da implementação e conseguir explicar como os módulos em espaço de usuário e de kernel se relacionam.

---

## 2. Arquitetura geral

A implementação possui alocação contígua de blocos no dispositivo `/dev/sdb`.

```text
Aplicação teste.c
       |
       v
Biblioteca libsopfs.c
       |
       v
open / read / write / ioctl
       |
       v
/dev/sopfs
       |
       v
Driver sopfs.c — espaço de kernel
       |
       v
read_block() / write_block()
       |
       v
/dev/sdb
```

A aplicação não acessa o disco diretamente. Ela envia solicitações ao dispositivo `/dev/sopfs`, e a lógica de arquivos e blocos é executada no driver em espaço de kernel.

---

## 3. Organização do disco

Os blocos possuem 512 bytes.

| Blocos | Conteúdo |
|---|---|
| 0 | Superbloco com o identificador `MAGIC` |
| 1–2 | Diretório com até 32 entradas |
| 3 | Mapa de bits dos blocos de dados |
| 4–259 | 256 blocos de dados |

### Superbloco

O bloco 0 contém o identificador `MAGIC`. Ele é utilizado pela função `check_formatted()` para verificar se o disco já foi formatado.

### Diretório

A estrutura `dir_entry` possui:

```c
struct dir_entry {
    char name[SOP_NAME_MAX];
    u32 start;
    u32 size;
    u32 nblocks;
};
```

- `name`: nome do arquivo.
- `start`: bloco inicial da região contígua.
- `size`: quantidade efetiva de bytes armazenados.
- `nblocks`: quantidade de blocos reservados.

Uma entrada está livre quando `name[0]` é igual a `0`.

Como os blocos 1 e 2 têm 512 bytes cada um e cada entrada ocupa 32 bytes:

$$
\frac{2 \times 512}{32} = 32 \text{ entradas}
$$

Portanto, o sistema suporta até 32 arquivos.

### Reserva fixa

Cada arquivo reserva exatamente 8 blocos:

$$
8 \times 512 = 4096 \text{ bytes}
$$

Assim, o tamanho máximo efetivo de um arquivo é de 4096 bytes.

---

## 4. Primitivas de leitura e escrita de blocos

Todas as operações no dispositivo passam pelas funções:

```c
int read_block(unsigned long block, void *buffer);
int write_block(unsigned long block, const void *buffer);
```

A função `block_io()` cria uma operação `bio`, indica o setor correspondente ao bloco e aguarda o término da operação.

A posição no disco é definida por:

```c
bio->bi_iter.bi_sector = block;
```

Como cada bloco tem 512 bytes e corresponde a um setor, o número do bloco também é usado como número do setor.

A distinção importante é:

- `sop_read()` e `sop_write()` manipulam dados de um arquivo;
- `read_block()` e `write_block()` manipulam blocos físicos do dispositivo.

Os metadados e os dados seguem pelos mesmos caminhos de acesso ao disco:

- diretório: blocos 1 e 2;
- mapa de blocos: bloco 3;
- dados: blocos 4 a 259.

---

## 5. Gerenciamento do espaço livre

O bloco 3 é usado como mapa de bits:

- `0`: bloco livre;
- `1`: bloco ocupado.

A função `bit_get()` verifica o bit correspondente a um bloco de dados.

```c
static int bit_get(const u8 *map, int i)
{
    return map[i / 8] & (1 << (i % 8));
}
```

Cada bit representa um bloco de dados.

### Alocação

A função `alloc_blocks()` implementa o algoritmo **first-fit**:

1. lê o mapa de bits;
2. percorre os blocos de dados;
3. procura uma sequência livre de 8 blocos;
4. marca esses blocos como ocupados;
5. escreve o mapa atualizado;
6. retorna o bloco inicial da região encontrada.

As regiões ocupadas pelos arquivos são contíguas. Por isso, o bloco inicial da entrada do diretório identifica toda a reserva do arquivo.

### Liberação

A função `free_blocks()` executa a operação inversa:

1. recebe o bloco inicial;
2. lê o mapa de bits;
3. limpa os bits da região reservada;
4. escreve o mapa atualizado.

Quando um arquivo é removido, seus dados não são apagados necessariamente, mas seus blocos passam a ser considerados livres pelo gerenciador.

---

## 6. Tradução de posição em endereço

Em `file_rw()`, uma posição dentro do arquivo é convertida em bloco físico e deslocamento dentro do bloco.

O bloco físico é calculado por:

$$
bi = start + \left\lfloor\frac{i}{512}\right\rfloor
$$

O deslocamento dentro do bloco é calculado por:

$$
oi = i \bmod 512
$$

Em código:

```c
u32 bi = e.start + i / BLOCK_SIZE_SOP;
u32 oi = i % BLOCK_SIZE_SOP;
```

Onde:

- `e.start`: bloco inicial reservado ao arquivo;
- `i`: posição dentro do arquivo;
- `bi`: bloco físico no disco;
- `oi`: deslocamento dentro do bloco físico.

Exemplo com `start = 12` e posição `i = 700`:

$$
bi = 12 + \left\lfloor\frac{700}{512}\right\rfloor = 13
$$

$$
oi = 700 \bmod 512 = 188
$$

Nesse caso, os dados correspondem ao bloco físico 13, deslocamento 188.

---

## 7. Operações sobre arquivos

### 7.1 Criação

Quando `SOPFS_OPEN` é chamado com `SOP_CREATE`:

1. `dir_find()` procura uma entrada livre no diretório.
2. `fs_create()` solicita uma região de 8 blocos livres.
3. `alloc_blocks()` reserva uma região contígua.
4. O nome, bloco inicial e número de blocos são gravados no diretório.

### 7.2 Escrita

A operação `sop_write()` percorre este fluxo:

```text
teste.c
  → libsopfs.c
  → write() em /dev/sopfs
  → sopfs_write()
  → file_rw(..., write = 1)
  → read_block() / write_block()
  → /dev/sdb
```

Dentro de `file_rw()`:

1. Verifica se o descritor permite escrita.
2. Lê a entrada do diretório.
3. Calcula o limite de 4096 bytes.
4. Converte a posição em bloco e deslocamento.
5. Lê o bloco atual.
6. Copia os dados da aplicação com `copy_from_user()`.
7. Escreve o bloco com `write_block()`.
8. Atualiza `size` no diretório quando necessário.

### 7.3 Leitura

A operação `sop_read()` percorre este fluxo:

```text
teste.c
  → libsopfs.c
  → read() em /dev/sopfs
  → sopfs_read()
  → file_rw(..., write = 0)
  → read_block()
  → /dev/sdb
```

Dentro de `file_rw()`:

1. Verifica se o descritor permite leitura.
2. Limita a leitura ao campo `size`.
3. Converte a posição em bloco e deslocamento.
4. Lê o bloco.
5. Copia os dados para o usuário com `copy_to_user()`.

O campo `size` representa a quantidade efetivamente utilizada pelo arquivo.

### 7.4 Remoção

A função `fs_remove()`:

1. procura o arquivo pelo nome;
2. impede a remoção de arquivos abertos;
3. limpa sua entrada no diretório;
4. chama `free_blocks()` para liberar os blocos;
5. registra a operação no log do kernel.

---

## 8. Demonstração prática

### 8.1 Preparação

A partir do diretório da implementação:

```bash
cd ~/sopfs
sudo insmod sopfs.ko disk=/dev/sdb
```

Verificar o dispositivo criado:

```bash
ls -l /dev/sopfs
sudo dmesg | grep sopfs
```

Em seguida, formatar o disco uma única vez:

```bash
./teste formatar
```

### 8.2 Criação e leitura

```bash
./teste escrever a.txt "arquivo A"
./teste escrever b.txt "arquivo B"
./teste escrever c.txt "arquivo C"
./teste ler b.txt
```

Saída esperada:

```text
b.txt: arquivo B
```

### 8.3 Remoção e reutilização

```bash
./teste remover b.txt
./teste escrever d.txt "arquivo D"
./teste ler d.txt
```

Como `b.txt` foi removido, o algoritmo `first-fit` poderá reutilizar a região contígua que estava reservada a ele. O resultado exato depende da posição dos demais arquivos no disco.

Os registros do módulo podem ser exibidos com:

```bash
sudo dmesg | grep sopfs
```

---

## 9. Teste de persistência

O teste deve ser realizado sem executar uma nova formatação.

### Passo 1 — formatar e escrever

```bash
./teste formatar
./teste escrever a.txt "arquivo persistente"
./teste ler a.txt
```

Remover o módulo:

```bash
sudo rmmod sopfs
```

### Passo 2 — reiniciar a VM

Reiniciar normalmente o sistema operacional.

### Passo 3 — carregar o módulo sem formatar

```bash
cd ~/sopfs
sudo insmod sopfs.ko disk=/dev/sdb
./teste ler a.txt
```

O conteúdo deverá ser recuperado, pois o superbloco, o diretório, o mapa de bits e os dados foram gravados no disco.

Não execute `./teste formatar` nessa etapa, pois a formatação apagaria o sistema já criado.

---

## 10. Simplificações e limitações

Devem ser explicitadas durante a apresentação:

- blocos de 512 bytes;
- apenas 256 blocos de dados;
- reserva fixa de 8 blocos por arquivo;
- arquivo máximo de aproximadamente 4 KB;
- alocação contígua com algoritmo `first-fit`;
- diretório único, sem hierarquia de diretórios;
- máximo de 32 arquivos;
- nomes de até 19 caracteres;
- não há integração com o VFS;
- não há cache de blocos;
- não há mecanismos de permissões por arquivo;
- não há suporte completo a acessos concorrentes;
- não há recuperação de falhas;
- não há suporte a `lseek`;
- não há truncamento real;
- reescrever um arquivo com menos dados não apaga os dados além do novo campo `size`;
- `/dev/sdb` é acessado diretamente, sem tabela de partições;
- arquivos maiores que 4096 bytes não são aceitos pelo limite atual da reserva.

Essas simplificações reduzem a complexidade e permitem demonstrar claramente alocação contígua, metadados, espaço livre e persistência.

---

## 11. Encerramento

Sugestão de conclusão:

> Implementamos um sistema de arquivos didático com alocação contígua. O `/dev/sdb` foi dividido logicamente em superbloco, diretório, mapa de bits e dados. O módulo em espaço de kernel gerencia os arquivos e acessa o disco por meio das funções `read_block()` e `write_block()`. A aplicação em espaço de usuário utiliza o dispositivo `/dev/sopfs` para executar formatação, criação, leitura, escrita e remoção. O teste demonstrou que a remoção libera blocos para reutilização e que os dados permanecem no disco após o reinício da máquina.

Os principais pontos que a equipe deve dominar são:

1. como o disco está organizado;
2. como os blocos são encontrados e liberados;
3. como uma posição vira endereço físico;
4. como a aplicação se comunica com o driver;
5. como funcionam leitura e escrita;
6. como funciona o teste de persistência;
7. quais são as simplificações e limitações da solução.