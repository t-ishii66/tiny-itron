# Copyright (c) 2000 by t-ishii66. All rights reserved. -----------------#
# lib/Makefile -- user-side service calls -> libc.a (linked by i386/Makefile)

CC      = gcc
CFLAGS  = -Wall -m32 -ffreestanding -fno-pie -fno-stack-protector \
          -fno-asynchronous-unwind-tables -g

OBJS    = lib.o

all: libc.a

libc.a: $(OBJS)
	rm -f $@
	ar rcs $@ $(OBJS)

# Rebuild every object when any header changes (see i386/Makefile).
HEADERS = $(wildcard ../include/*.h)
$(OBJS): $(HEADERS)

%.o: %.c
	$(CC) -c $(CFLAGS) $<

clean:
	rm -f *.o libc.a

.PHONY: all clean
