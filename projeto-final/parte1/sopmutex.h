#ifndef SOPMUTEX_H
#define SOPMUTEX_H

#include <linux/ioctl.h>

#define SOP_MUTEX_LOCK   _IO('M', 1)
#define SOP_MUTEX_UNLOCK _IO('M', 2)

#endif