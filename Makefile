# Top-level Makefile for tiny-itron
#
#   kernel/  ITRON services        -> kernel/libkernel.a
#   lib/     user-side calls       -> lib/libc.a
#   i386/    boot, CPU, devices    -> links both into i386/_kernel, builds i386/i386

all:
	$(MAKE) -C kernel
	$(MAKE) -C lib
	$(MAKE) -C i386

clean:
	$(MAKE) -C kernel clean
	$(MAKE) -C lib clean
	$(MAKE) -C i386 clean

.PHONY: all clean
