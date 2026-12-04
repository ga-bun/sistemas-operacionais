#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#include <sys/ioctl.h>
#include "sopmutex.h"

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);

	int fd = open("/dev/sopmutex", O_RDWR);
	if (fd < 0) {
		perror("open");
		return EXIT_FAILURE;
	}

	if (ioctl(fd, SOP_MUTEX_LOCK) < 0) {
		fprintf(stderr, "[%d] LOCK falhou: %s\n", getpid(), strerror(errno));
		close(fd);
		return EXIT_FAILURE;
	}

	printf("[%d] Primeiro LOCK adquirido\n", getpid());
	if (ioctl(fd, SOP_MUTEX_LOCK) == 0) {
		fprintf(stderr, "[%d] ERRO: segundo LOCK foi adquirido\n", getpid());
		close(fd);
		return EXIT_FAILURE;
	}

	if (errno != EDEADLK) {
		fprintf(stderr, "[%d] Segundo LOCK falhou inesperadamente: %s\n",
			getpid(), strerror(errno));
		close(fd);
		return EXIT_FAILURE;
	}

	printf("[%d] Segundo LOCK retornou EDEADLK, como esperado\n", getpid());

	if (close(fd) < 0) {
		perror("close");
		return EXIT_FAILURE;
	}

	printf("[%d] Descritor fechado sem liberar o mutex\n", getpid());
	return EXIT_SUCCESS;
}
