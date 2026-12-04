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

	printf("[%d] ENTROU na regiao critica; aguardando 30 segundos\n",
		getpid());
	sleep(30);
	printf("[%d] SAIU da regiao critica\n", getpid());

	if (ioctl(fd, SOP_MUTEX_UNLOCK) < 0) {
		fprintf(stderr, "[%d] UNLOCK falhou: %s\n", getpid(), strerror(errno));
		close(fd);
		return EXIT_FAILURE;
	}

	if (close(fd) < 0) {
		perror("close");
		return EXIT_FAILURE;
	}
	return EXIT_SUCCESS;
}
