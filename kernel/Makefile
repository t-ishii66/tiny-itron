# Copyright (c) 2000 by t-ishii66. All rights reserved. -----------------#
# kernel/Makefile -- ITRON services -> libkernel.a (linked by i386/Makefile)

CC      = gcc
CFLAGS  = -Wall -m32 -ffreestanding -fno-pie -fno-stack-protector \
          -fno-asynchronous-unwind-tables -g

OBJS    = syscall.o sched.o sys_tsk.o sys_sem.o sys_dtq.o sys_mbf.o user.o

all: libkernel.a

libkernel.a: $(OBJS)
	rm -f $@
	ar rcs $@ $(OBJS)

# Rebuild every object when any header changes (see i386/Makefile).
HEADERS = $(wildcard *.h ../i386/*.h ../include/*.h)
$(OBJS): $(HEADERS)

%.o: %.c
	$(CC) -c $(CFLAGS) $<

clean:
	rm -f *.o libkernel.a

.PHONY: all clean
