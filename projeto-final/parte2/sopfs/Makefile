obj-m := sopfs.o
KDIR ?= /lib/modules/$(shell uname -r)/build

all: modulo teste

modulo:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules

teste: teste.c libsopfs.c sopfs.h sopfs_ioctl.h
	$(CC) -Wall -o teste teste.c libsopfs.c

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
	rm -f teste
