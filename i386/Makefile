# Copyright (c) 2000 by t-ishii66. All rights reserved. -----------------#
# i386/Makefile -- build the bootable image i386/i386
#
#   boot/boot.s ──as/ld──▶ boot/boot   (512-byte boot sector, raw binary)
#   *.s *.c     ──as/gcc─▶ *.o ─┐
#   ../kernel/libkernel.a ──────┼─ld (kernel.ld)──▶ _kernel (ELF, symbols for GDB)
#   ../lib/libc.a ──────────────┘
#   _kernel     ──objcopy -O binary──▶ kernel  (raw image, starts at 0x3000)
#   boot/boot + kernel ──cat──▶ i386       (written to the floppy by run.sh)

CC      = gcc
AS      = as
LD      = ld
OBJCOPY = objcopy

# -m32 / --32 / -m elf_i386 : 32-bit x86 code on a 64-bit host
# -ffreestanding            : no hosted C library (we still get <stdarg.h>)
# -fno-pie                  : absolute addresses, as kernel.ld expects
# -fno-stack-protector      : the canary check would call into libc
# -fno-asynchronous-unwind-tables : no .eh_frame (nothing would use it)
# -g                        : debug info in _kernel for GDB
CFLAGS  = -Wall -m32 -ffreestanding -fno-pie -fno-stack-protector \
          -fno-asynchronous-unwind-tables -g
ASFLAGS = --32 -g
# The kernel has one RWX segment and no GNU-stack note on purpose (there is
# no OS to enforce W^X); silence the two linker warnings about that.
LDFLAGS = -m elf_i386 -T kernel.ld --no-warn-rwx-segments --no-warn-execstack

# The order does not matter: kernel.ld puts .start (start.s) at 0x3000.
OBJS    = start.o main.o video.o intr.o interrupt.o proc.o keyboard.o smp.o page.o

# Built first by the top-level Makefile (kernel/ then lib/).
LIBS    = ../kernel/libkernel.a ../lib/libc.a

# boot.s loads SECTORS (= 128) sectors, so the raw kernel image must not
# exceed 128 * 512 bytes.  Keep in sync with SECTORS in boot/boot.s.
KERNEL_MAX = 65536

all: i386

i386: boot/boot kernel
	cat boot/boot kernel > i386

boot/boot: boot/boot.s
	$(AS) --32 -o boot/boot.o boot/boot.s
	$(LD) -m elf_i386 --oformat binary -Ttext 0x0 -e start -o boot/boot boot/boot.o

kernel: $(OBJS) $(LIBS) kernel.ld
	$(LD) $(LDFLAGS) -o _kernel $(OBJS) $(LIBS)
	$(OBJCOPY) -O binary _kernel kernel
	@size=$$(wc -c < kernel); \
	if [ $$size -gt $(KERNEL_MAX) ]; then \
		echo "kernel is $$size bytes; boot.s loads only $(KERNEL_MAX)"; \
		rm -f kernel; exit 1; \
	fi

# Every object is rebuilt when any header changes.  Coarse, but a stale
# object compiled against an old struct layout (say, T_TSK) is a bug that
# is very hard to see, and the whole build takes a few seconds.
HEADERS = $(wildcard *.h ../kernel/*.h ../include/*.h)
$(OBJS): $(HEADERS)

%.o: %.c
	$(CC) -c $(CFLAGS) $<
%.o: %.s
	$(AS) $(ASFLAGS) -o $@ $<

clean:
	rm -f *.o boot/boot.o boot/boot _kernel kernel i386

.PHONY: all clean
