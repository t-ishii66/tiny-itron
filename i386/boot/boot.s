# Copyright (c) 2000 by t-ishii66. All rights reserved. -----------------#
# boot.s -- Boot sector (first 512 bytes of the floppy image)
#
# The BIOS reads sector 0 of the boot floppy into linear 0x7C00, checks
# the 0xAA55 signature at offset 510, and jumps there in 16-bit real mode.
# This file is that sector.  Its only job is to copy the rest of the
# floppy (the kernel image) into memory and jump to it.
#
#   1. Move ourselves from 0x7C00 to 0x70000 (out of the way, see below)
#   2. Print a banner with the BIOS (INT 0x10)
#   3. Read SECTORS sectors from the floppy into linear 0x3000 (INT 0x13)
#   4. Far jump to 0x0300:0000 (linear 0x3000) = start in start.s
#
# Floppy image (built by `cat boot/boot kernel > i386` in i386/Makefile):
#
#   sector 0          boot  (this file, 512 bytes)
#   sector 1 ...      kernel (start.s + C code, linked at 0x3000)
#
# Why the kernel is loaded at 0x3000:
#   The application processor (CPU 1) is started with a SIPI whose vector
#   byte V makes it begin at linear V * 0x1000 in real mode.  start.s must
#   therefore sit on a 4 KB boundary below 1 MB; 0x3000 (V = 3) is the
#   first such boundary above the IVT/BIOS data area (0x0000-0x04FF) that
#   leaves room for the real-mode stack start.s uses (0x0500-0x2FFF).
#
# Why we relocate to 0x70000:
#   The kernel is loaded at 0x3000-0x12FFF (SECTORS * 512 bytes), which
#   covers 0x7C00, where the BIOS put us.  Reading the kernel would
#   overwrite the code doing the reading.  0x70000 is simply a free spot
#   well above the load area and below the EBDA (~0x9FC00); any such
#   address would do.
#
# Real mode addressing: linear = segment * 16 + offset.
#   0x07C0:0000 = 0x7C00   0x7000:0000 = 0x70000   0x0300:0000 = 0x3000

.equ BOOT_SEG,  0x07c0		# where the BIOS loaded us (0x7C00)
.equ RELOC_SEG, 0x7000		# where we move ourselves (0x70000)
.equ LOAD_SEG,  0x0300		# where the kernel goes   (0x3000)

# Number of sectors to load = maximum kernel image size / 512.
# 128 sectors = 64 KB, so the kernel occupies 0x3000-0x12FFF at most.
# i386/Makefile fails the build if the kernel binary grows beyond this.
.equ SECTORS,   128

# 1.44 MB floppy geometry, needed to turn a sector number into the
# cylinder/head/sector triple that INT 0x13 AH=02h expects.
.equ SPT,       18		# sectors per track
.equ HEADS,     2		# heads (disk sides)

.code16
.text
.globl start
start:
# --- 1. Relocate this sector from 0x7C00 to 0x70000 ------------------------#
		movw	$BOOT_SEG, %ax
		movw	%ax, %ds	# DS:SI = 0x07C0:0000 (source = ourselves)
		xorw	%si, %si
		movw	$RELOC_SEG, %ax
		movw	%ax, %es	# ES:DI = 0x7000:0000 (destination)
		xorw	%di, %di
		movw	$512, %cx	# CX = byte count (one sector)
		cld			# copy upward (SI/DI increment)
		rep	movsb		# copy CX bytes DS:SI -> ES:DI

		# Far jump into the copy.  This reloads CS with RELOC_SEG, so
		# from now on IP = offsets inside the relocated sector.
		ljmp	$RELOC_SEG, $relocated

relocated:
		# AX still holds RELOC_SEG.  Point DS (data: banner string) and
		# SS (stack) at the relocated segment.  SP = 0x1000 gives a
		# stack at 0x70200-0x70FFF, just above our 512 bytes of code.
		movw	%ax, %ds
		movw	%ax, %ss
		movw	$0x1000, %sp

# --- 2. Print the banner ----------------------------------------------------#
# INT 0x10 AH=0Eh ("teletype output") prints the character in AL at the
# cursor and advances the cursor.  lodsb loads the byte at DS:SI into AL
# and increments SI, so this loop walks the string until its 0 byte.
		movw	$banner, %si
print:
		lodsb			# AL = next character, SI++
		testb	%al, %al	# end of string?
		jz	load
		movb	$0x0e, %ah	# AH = 0Eh: teletype output
		int	$0x10
		jmp	print

# --- 3. Load the kernel -----------------------------------------------------#
# Read one sector per INT 0x13 call.  Sector number N (1 .. SECTORS) goes
# to linear 0x3000 + (N - 1) * 512.  Instead of advancing the offset BX
# (which wraps at 64 KB), we keep BX = 0 and advance ES by 512 / 16 =
# 0x20 paragraphs per sector, so ES:0000 always points at the next slot.
#
# Register use in this loop:
#   SI = current sector number (logical, 0 = boot sector)
#   ES = destination segment
load:
		movw	$LOAD_SEG, %ax
		movw	%ax, %es	# ES = 0x0300 (linear 0x3000)
		movw	$1, %si		# first kernel sector (0 is this sector)

next_sector:
		# Convert logical sector SI into CHS:
		#   cylinder = SI / (SPT * HEADS)
		#   head     = (SI % (SPT * HEADS)) / SPT
		#   sector   = (SI % SPT) + 1       (CHS sectors count from 1)
		# divb divides AX by an 8-bit register: AL = quotient,
		# AH = remainder.  SI <= 128, so every quotient fits in 8 bits.
		movw	%si, %ax
		movb	$SPT * HEADS, %bl
		divb	%bl		# AL = cylinder, AH = sector within cylinder
		movb	%al, %ch	# CH = cylinder
		movb	%ah, %al
		xorb	%ah, %ah	# AX = sector within cylinder
		movb	$SPT, %bl
		divb	%bl		# AL = head, AH = sector within track (0-based)
		movb	%al, %dh	# DH = head
		movb	%ah, %cl
		incb	%cl		# CL = sector (1-based)

		# INT 0x13 AH=02h: read AL sectors from drive DL at CH/DH/CL
		# into ES:BX.  A read error (CF=1) is not checked: QEMU's
		# floppy does not fail, and a real drive would need retries
		# and a reset, which is more code than this sector is about.
		movb	$0, %dl		# DL = drive 0 (floppy A:)
		xorw	%bx, %bx	# BX = 0 (offset within ES)
		movb	$0x02, %ah	# AH = 02h: read sectors
		movb	$1, %al		# AL = 1 sector
		int	$0x13

		movw	%es, %ax
		addw	$0x20, %ax	# ES += 512 / 16: next 512-byte slot
		movw	%ax, %es
		incw	%si		# next sector
		cmpw	$SECTORS, %si
		jbe	next_sector	# loop while SI <= SECTORS

# --- 4. Jump to start.s -----------------------------------------------------#
# CS:IP = 0x0300:0000, the same values the SIPI gives CPU 1, so both
# CPUs enter start.s in exactly the same state.
		ljmp	$LOAD_SEG, $0

banner:
		.ascii	"Booting TinyITRON 0.2.0 ..."
		.byte	0x0d, 0x0a, 0	# CR, LF, end of string

# --- Boot signature ---------------------------------------------------------#
# The BIOS only boots a sector whose bytes 510-511 are 0x55 0xAA.
# .org 510 pads with zeros up to byte 510 (and fails to assemble if the
# code above has grown past it).
		.org	510
		.word	0xaa55
