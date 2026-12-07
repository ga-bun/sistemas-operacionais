/* Definicoes compartilhadas entre o driver e a aplicacao */
#ifndef SOPFS_IOCTL_H
#define SOPFS_IOCTL_H

#include <linux/ioctl.h>

#define SOP_NAME_MAX 20		/* inclui o '\0' */

#define SOP_RDONLY 0
#define SOP_WRONLY 1
#define SOP_RDWR   2
#define SOP_CREATE 4

struct sop_args {
	char name[SOP_NAME_MAX];
	int  flags;
};

#define SOPFS_FORMAT _IO('S', 1)
#define SOPFS_OPEN   _IOW('S', 2, struct sop_args)
#define SOPFS_REMOVE _IOW('S', 3, struct sop_args)

#endif
