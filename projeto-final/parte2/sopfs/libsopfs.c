// Biblioteca do programa em espaço de usuário

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include "sopfs.h"

static int command(unsigned long cmd, const char *name, int flags)
{
	struct sop_args a = { .flags = flags };
	int fd, err;

	if (name) {
		if (strlen(name) >= SOP_NAME_MAX) {
			errno = ENAMETOOLONG;
			return -1;
		}
		strcpy(a.name, name);
	}
	fd = open("/dev/sopfs", O_RDWR);
	if (fd < 0)
		return -1;
	if (ioctl(fd, cmd, &a) < 0) {
		err = errno;
		close(fd);
		errno = err;
		return -1;
	}
	if (cmd == SOPFS_OPEN)
		return fd;	/* o fd passa a representar o arquivo */
	close(fd);
	return 0;
}

int sop_format(void) { return command(SOPFS_FORMAT, NULL, 0); }
int sop_open(const char *name, int flags) { return command(SOPFS_OPEN, name, flags); }
int sop_remove(const char *name) { return command(SOPFS_REMOVE, name, 0); }
ssize_t sop_read(int fd, void *buf, size_t len) { return read(fd, buf, len); }
ssize_t sop_write(int fd, const void *buf, size_t len) { return write(fd, buf, len); }
int sop_close(int fd) { return close(fd); }
