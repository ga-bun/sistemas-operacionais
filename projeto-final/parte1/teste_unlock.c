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
	int fd = open("/dev/sopmutex", O_RDWR);
	if (fd < 0) {
		perror("open");
		return EXIT_FAILURE;
	}

	printf("[%d] Tentando UNLOCK sem ter adquirido o mutex\n", getpid());
	if (ioctl(fd, SOP_MUTEX_UNLOCK) == 0) {
		fprintf(stderr, "[%d] ERRO: UNLOCK foi aceito sem propriedade\n",
			getpid());
		if (close(fd) < 0)
			perror("close");
		return EXIT_FAILURE;
	}

	int ioctl_errno = errno;
	if (ioctl_errno != EPERM) {
		fprintf(stderr, "[%d] UNLOCK falhou inesperadamente: %s\n",
			getpid(), strerror(ioctl_errno));
		if (close(fd) < 0)
			perror("close");
		return EXIT_FAILURE;
	}

	printf("[%d] UNLOCK retornou EPERM, como esperado\n", getpid());

	if (close(fd) < 0) {
		perror("close");
		return EXIT_FAILURE;
	}
	return EXIT_SUCCESS;
}
