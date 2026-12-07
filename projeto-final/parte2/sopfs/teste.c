#include <stdio.h>
#include <string.h>
#include "sopfs.h"

static int escrever(const char *nome, const char *texto)
{
	int fd = sop_open(nome, SOP_CREATE | SOP_WRONLY);
	ssize_t n;

	if (fd < 0) {
		perror("sop_open");
		return 1;
	}
	n = sop_write(fd, texto, strlen(texto));
	if (n < 0)
		perror("sop_write");
	else
		printf("%s: %zd bytes escritos\n", nome, n);
	sop_close(fd);
	return n != (ssize_t)strlen(texto);
}

static int ler(const char *nome)
{
	int fd = sop_open(nome, SOP_RDONLY);
	char buf[100];
	ssize_t n;

	if (fd < 0) {
		perror("sop_open");
		return 1;
	}
	printf("%s: ", nome);
	while ((n = sop_read(fd, buf, sizeof(buf))) > 0)
		fwrite(buf, 1, n, stdout);
	printf("\n");
	if (n < 0)
		perror("sop_read");
	sop_close(fd);
	return n < 0;
}

static int remover(const char *nome)
{
	if (sop_remove(nome) < 0) {
		perror("sop_remove");
		return 1;
	}
	printf("%s removido\n", nome);
	return 0;
}

int main(int argc, char **argv)
{
	if (argc == 2 && !strcmp(argv[1], "formatar")) {
		if (sop_format() < 0) {
			perror("sop_format");
			return 1;
		}
		puts("formatado");
		return 0;
	}
	if (argc == 4 && !strcmp(argv[1], "escrever"))
		return escrever(argv[2], argv[3]);
	if (argc == 3 && !strcmp(argv[1], "ler"))
		return ler(argv[2]);
	if (argc == 3 && !strcmp(argv[1], "remover"))
		return remover(argv[2]);

	printf("uso: %s formatar | escrever NOME TEXTO | ler NOME | remover NOME\n",
	       argv[0]);
	return 1;
}
