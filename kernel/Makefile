# Copyright (c) 2000 by t-ishii66. All rights reserved. -----------------#
# kernel/Makefile -- ITRON services -> libkernel.a (linked by i386/Makefile)

CC      = gcc
CFLAGS  = -Wall -m32 -ffreestanding -fno-pie -fno-stack-protector \
          -fno-asynchronous-unwind-tables -g

OBJS    = syscall.o sched.o sys_tsk.o user.o

all: libkernel.a

libkernel.a: $(OBJS)
	rm -f $@
	ar rcs $@ $(OBJS)

%.o: %.c
	$(CC) -c $(CFLAGS) $<

clean:
	rm -f *.o libkernel.a

.PHONY: all clean
