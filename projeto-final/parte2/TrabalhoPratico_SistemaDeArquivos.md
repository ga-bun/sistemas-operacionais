**Instituto Federal de Santa Catarina**
Campus São José · Engenharia de Telecomunicações
Sistemas Operacionais – SOP

# Trabalho Prático: Implementação de um Sistema de Arquivos

## 1 Objetivo

Desenvolver um sistema de arquivos simplificado, implementado na forma de um driver de dispositivo do Linux, explorando os conceitos de organização, alocação e gerenciamento de blocos em dispositivos de armazenamento.

O sistema deverá ser desenvolvido com finalidade essencialmente didática. Portanto, a implementação deverá ser a mais reduzida e simples possível, privilegiando a clareza do código e dos algoritmos empregados, em detrimento da eficiência, da generalidade ou da quantidade de funcionalidades.

As equipes poderão estabelecer restrições e adotar simplificações que reduzam a complexidade da implementação, desde que sejam preservados os conceitos fundamentais da técnica de alocação escolhida.

Não se pretende desenvolver um sistema de arquivos de uso geral, mas sim demonstrar, de forma clara, os mecanismos fundamentais envolvidos na sua implementação.

## 2 Ambiente de desenvolvimento

Sugere-se utilizar uma máquina virtual Linux no VirtualBox, à qual deverá ser acrescentado um disco virtual destinado exclusivamente ao sistema de arquivos a ser desenvolvido.

O disco adicional, por exemplo `/dev/sdb`, poderá ser utilizado diretamente pelo driver, sem a necessidade de criação de uma tabela de partições (MBR ou GPT).

A equipe poderá utilizar apenas uma pequena região do dispositivo de armazenamento, não sendo necessário gerenciar toda a capacidade do disco.

O disco utilizado pelo sistema operacional não deverá ser modificado durante os experimentos.

Não é necessária a integração do sistema de arquivos desenvolvido com o VFS (*Virtual File System*) do Linux.

## 3 Modalidades de implementação

Cada equipe deverá implementar **uma** das duas modalidades descritas a seguir, tomando como referência as técnicas de alocação apresentadas no material didático da disciplina (Maziero).

### 3.1 Modalidade A – Alocação contígua

Implementar um sistema de arquivos utilizando a técnica de alocação contígua de blocos.

Os blocos de dados de um arquivo deverão ocupar posições consecutivas no dispositivo de armazenamento.

A equipe deverá definir um mecanismo de alocação e liberação de blocos, podendo estabelecer restrições quanto ao tamanho e ao crescimento dos arquivos, de forma a simplificar a implementação.

### 3.2 Modalidade B – Alocação indexada simples

Implementar um sistema de arquivos utilizando a técnica de alocação indexada simples.

Cada arquivo deverá possuir uma estrutura de indexação que permita localizar seus blocos de dados no dispositivo de armazenamento.

Os blocos de dados de um arquivo não necessitam ocupar posições consecutivas no disco.

Não é necessária a implementação de múltiplos níveis de indexação.

## 4 Arquitetura do sistema

A Figura 1 apresenta uma possível organização do sistema a ser desenvolvido.

```mermaid
flowchart TD
    A["Aplicação em espaço de usuário"] -->|"Interface definida pela equipe"| B
    subgraph D["Driver de dispositivo"]
        B["Operações sobre arquivos<br/>Formatação, criação, abertura, fechamento,<br/>leitura, escrita e remoção"] --> C["Alocação de blocos e gerenciamento de espaço livre"]
        C --> E["Primitivas de acesso ao disco<br/>read_block() e write_block()"]
    end
    E --> F["Camada de acesso a dispositivos de bloco do Linux"]
    F --> G[("Disco virtual – /dev/sdb")]
```

*Figura 1: Organização proposta para o sistema de arquivos.*

A interface de comunicação entre a aplicação e o driver fica a critério da equipe.

Poderão ser utilizadas as operações convencionais `open()`, `close()`, `read()`, `write()` e `ioctl()`, entre outras.

Entretanto, a lógica de gerenciamento do sistema de arquivos deverá ser implementada no próprio driver, em espaço de kernel.

## 5 Requisitos funcionais

Independentemente da modalidade escolhida, o sistema de arquivos deverá disponibilizar, no mínimo, as seguintes operações:

- Formatação do dispositivo de armazenamento;
- Criação de arquivos;
- Abertura de arquivos;
- Fechamento de arquivos;
- Leitura de dados de arquivos;
- Escrita de dados em arquivos;
- Remoção de arquivos.

O sistema deverá possuir um mecanismo de gerenciamento dos blocos livres e ocupados.

A operação de formatação deverá inicializar as estruturas de dados necessárias ao funcionamento do sistema de arquivos.

Os arquivos armazenados deverão permanecer disponíveis após o encerramento da aplicação e a reinicialização normal do sistema operacional, sem a necessidade de uma nova formatação.

## 6 Primitivas de acesso ao disco

O driver deverá possuir duas funções claramente identificáveis, responsáveis pelas operações elementares de leitura e escrita de blocos no dispositivo de armazenamento.

Como sugestão, essas funções poderão apresentar os seguintes protótipos:

```c
int read_block(unsigned long block, void *buffer);

int write_block(unsigned long block,
                const void *buffer);
```

Os nomes das funções, seus parâmetros e o tamanho dos blocos poderão ser definidos pela equipe.

Todos os acessos aos blocos do dispositivo de armazenamento, sejam eles destinados ao armazenamento de dados ou de metadados, deverão ocorrer através dessas primitivas.

Deverá existir uma clara distinção entre as funções responsáveis pela leitura e escrita de arquivos e as funções responsáveis pela leitura e escrita de blocos no disco.

## 7 Simplificações e decisões de implementação

Considerando o caráter didático do trabalho, recomenda-se que sejam adotadas simplificações que permitam reduzir o tamanho e a complexidade do código desenvolvido.

Ficam a critério da equipe, entre outros aspectos:

- O tamanho dos blocos;
- A quantidade de blocos do disco a ser utilizada;
- A organização das estruturas de dados no disco;
- O mecanismo de gerenciamento de espaço livre;
- O número máximo de arquivos;
- O tamanho máximo dos arquivos;
- O número máximo de arquivos abertos simultaneamente;
- O tamanho máximo dos nomes dos arquivos;
- A interface de comunicação entre a aplicação e o driver.

O sistema de arquivos poderá possuir um único nível de organização de arquivos, não sendo necessária a implementação de uma hierarquia de diretórios.

Também não são exigidos:

- Mecanismos de cache de blocos;
- Mecanismos de recuperação de falhas;
- Suporte a acessos concorrentes;
- Mecanismos de controle de permissões;
- Integração com o VFS do Linux.

As restrições e simplificações adotadas deverão ser explicitadas e justificadas pela equipe.

## 8 Aplicação de teste

A equipe deverá desenvolver uma aplicação em espaço de usuário que permita demonstrar o funcionamento do sistema de arquivos.

A aplicação deverá permitir verificar, no mínimo:

- A formatação do dispositivo de armazenamento;
- A criação de diferentes arquivos;
- A escrita e posterior leitura de dados;
- A remoção de arquivos e a liberação dos respectivos blocos;
- A persistência dos dados armazenados.

Não é necessária a implementação de uma interface gráfica. A aplicação de teste deverá ser tão simples quanto possível.

## 9 Apresentação do trabalho

Durante a apresentação, a equipe deverá demonstrar o funcionamento do sistema desenvolvido e explicar:

1. A organização das estruturas de dados no disco;
2. As primitivas de leitura e escrita de blocos;
3. O algoritmo de alocação e liberação de blocos;
4. O mecanismo de gerenciamento do espaço livre;
5. A tradução de uma posição dentro de um arquivo para um endereço de bloco no disco;
6. O funcionamento das operações de leitura e escrita de arquivos;
7. As simplificações e limitações da solução desenvolvida.

Todos os integrantes da equipe deverão demonstrar conhecimento dos mecanismos implementados.

A clareza e a simplicidade da implementação serão consideradas critérios de avaliação do trabalho. A inclusão de funcionalidades adicionais não deverá comprometer esses aspectos.

## A Exemplos de utilização do sistema de arquivos

Os exemplos a seguir ilustram o comportamento esperado do sistema de arquivos desenvolvido pela equipe.

A interface apresentada deverá ser tomada como referência para a implementação das operações sobre arquivos. Os nomes das funções e seus parâmetros poderão ser adaptados pela equipe.

As funções utilizadas nos exemplos deverão encaminhar as solicitações ao driver de dispositivo, no qual deverão estar implementados os mecanismos de gerenciamento do sistema de arquivos.

### A.1 Criação e escrita de um arquivo

O programa a seguir cria um arquivo denominado `teste.txt`, escreve uma mensagem e fecha o arquivo.

```c
#include <stdio.h>
#include <string.h>
#include "sopfs.h"

int main(void)
{
    int fd;
    char msg[] = "Sistemas Operacionais - IFSC";

    fd = sop_open("teste.txt", SOP_CREATE | SOP_WRONLY);
    if (fd < 0) {
        printf("Erro na abertura do arquivo\n");
        return 1;
    }

    if (sop_write(fd, msg, strlen(msg)) != strlen(msg)) {
        printf("Erro na escrita do arquivo\n");
        sop_close(fd);
        return 1;
    }

    sop_close(fd);
    return 0;
}
```

Ao final da execução do programa, os dados e os metadados associados ao arquivo deverão estar armazenados no dispositivo de armazenamento.

### A.2 Abertura e leitura de um arquivo

O programa a seguir abre o arquivo criado pelo programa anterior, lê seu conteúdo e apresenta os dados na saída padrão.

```c
#include <stdio.h>
#include "sopfs.h"

int main(void)
{
    int fd;
    int n;
    char buffer[100];

    fd = sop_open("teste.txt", SOP_RDONLY);
    if (fd < 0) {
        printf("Erro na abertura do arquivo\n");
        return 1;
    }

    n = sop_read(fd, buffer, sizeof(buffer) - 1);
    if (n < 0) {
        printf("Erro na leitura do arquivo\n");
        sop_close(fd);
        return 1;
    }

    buffer[n] = '\0';
    printf("%s\n", buffer);

    sop_close(fd);
    return 0;
}
```

A saída esperada é:

```
Sistemas Operacionais - IFSC
```

### A.3 Verificação da persistência dos dados

Para verificar a persistência dos dados, sugere-se a realização do seguinte experimento:

1. Carregar o driver de dispositivo;
2. Formatar o dispositivo de armazenamento;
3. Executar o programa de criação e escrita;
4. Reinicializar o sistema operacional;
5. Carregar novamente o driver de dispositivo, sem realizar uma nova formatação;
6. Executar o programa de leitura;
7. Verificar se o conteúdo recuperado corresponde ao conteúdo originalmente escrito.

### A.4 Observações

A interface apresentada constitui uma referência de utilização do sistema de arquivos, não sendo necessário reproduzir integralmente a interface POSIX.

A comunicação entre as funções utilizadas pela aplicação e o driver de dispositivo poderá ser implementada através de chamadas `open()`, `read()`, `write()`, `ioctl()` ou outros mecanismos definidos pela equipe.

A implementação das funções em espaço de usuário deverá se restringir à comunicação com o driver. O gerenciamento dos arquivos e dos blocos de armazenamento deverá ocorrer em espaço de kernel.
