/* Biblioteca da aplicacao: apenas repassa os pedidos ao driver */
#ifndef SOPFS_H
#define SOPFS_H

#include <sys/types.h>
#include "sopfs_ioctl.h"

int     sop_format(void);
int     sop_open(const char *name, int flags);
ssize_t sop_read(int fd, void *buf, size_t len);
ssize_t sop_write(int fd, const void *buf, size_t len);
int     sop_close(int fd);
int     sop_remove(const char *name);

#endif
