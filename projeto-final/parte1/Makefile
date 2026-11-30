obj-m += sopmutex.o

KDIR ?= /lib/modules/$(shell uname -r)/build
PWD  := $(shell pwd)

all: modulo teste

modulo:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

teste: teste.c sopmutex.h
	$(CC) -Wall -O2 -o teste teste.c

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
	rm -f teste
