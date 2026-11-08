# genasm.md

Target file: `i386/genasm.c`

## Overview

A host tool that outputs the binary data of the GDT (Global Descriptor Table) as assembly source (`table.s`). It runs on the host at kernel build time and generates the GDT entries as byte sequences in `.byte` directives. It is not code of the kernel itself but part of the build system.

The generated `table.s` is assembled as 16-bit code and used as the GDT in the kernel's boot sequence.

## Constants and Macros

### genasm.c

| Constant | Value | Description |
|------|------|------|
| `A_ASM` | `"table.s"` | Output file name |

### 386.h (Segment Types)

| Constant | Value | Description |
|------|------|------|
| `ST_CODE` | `0x9a` | Code segment (executable, readable, with Accessed bit) |
| `ST_DATA` | `0x92` | Data segment (readable/writable, with Accessed bit) |
| `ST_STACK` | `0x96` | Stack segment (readable/writable, expand-down, with Accessed bit) |
| `ST_TSS` | `0x89` | TSS segment (unused in genasm.c, used in 386.c) |
| `ST_CALL` | `0x84` | Call gate (unused in genasm.c) |

### 386.h (Bit Width Specifiers)

| Constant | Value | Description |
|------|------|------|
| `_16BIT` | `0x00` | 16-bit segment (D/B=0, G=0) |
| `_32BIT` | `0xc0` | 32-bit segment (D/B=1, G=1: limit has 4KB granularity) |

### 386.h (Gate Types)

| Constant | Value | Description |
|------|------|------|
| `GT_INTR` | `0x8e` | Interrupt gate (unused in genasm.c) |
| `GT_TRAP` | `0x8f` | Trap gate (unused in genasm.c) |
| `GT_CALL` | `0x8c` | Call gate (unused in genasm.c) |

## Structures and Types

### seg_t (386.h)

```c
typedef struct seg {
    unsigned short  limit_l;    /* lower 16 bits of limit */
    unsigned short  base_l;     /* lower 16 bits of base address */
    unsigned char   base_m;     /* middle 8 bits of base address (bits 16-23) */
    unsigned char   type;       /* type + DPL + P bit */
    unsigned char   limit_h;    /* upper 4 bits of limit + G/D/L/AVL flags */
    unsigned char   base_h;     /* upper 8 bits of base address (bits 24-31) */
} seg_t;
```

An 8-byte structure for an x86 GDT/LDT segment descriptor. Its fields are set with `set_gdt()`, and it is output as a byte sequence by `gen_asm()`.

### gate_t (386.h)

```c
typedef struct gate {
    unsigned short  offset_l;   /* lower 16 bits of offset */
    unsigned short  sel;        /* segment selector */
    unsigned char   count;      /* parameter count (for call gates) */
    unsigned char   type;       /* gate type + DPL + P bit */
    unsigned short  offset_h;   /* upper 16 bits of offset */
} gate_t;
```

An 8-byte structure for an x86 gate descriptor. It is not used directly in genasm.c (IDT setup is done by `set_gate()` in `386.c`).

## Global Variables

| Variable name | Type | Size | Description |
|--------|------|--------|------|
| `gdt[32]` | `seg_t` | 256 bytes (32 x 8) | GDT entry array. Set with `set_gdt()` and output as a byte sequence by `gen_asm()` |
| `idt[256]` | `seg_t` | 2048 bytes (256 x 8) | IDT entry array. Unused in genasm.c (declaration only) |

## Function Reference

### set_gdt

```c
void set_gdt(short n, unsigned long base, unsigned long limit,
             unsigned char type, unsigned char dpl, unsigned char gda);
```

**Summary:** Sets a GDT entry. The same logic as the 386.c version.

**Arguments:**

| Parameter | Type | Description |
|------------|------|------|
| `n` | `short` | Selector value (a multiple of 8, e.g. 0x08, 0x20). Internally divided by 8 to convert to an index |
| `base` | `unsigned long` | Segment base address (32 bits) |
| `limit` | `unsigned long` | Segment limit (20 bits) |
| `type` | `unsigned char` | Segment type (`ST_CODE`, `ST_DATA`, `ST_STACK`) |
| `dpl` | `unsigned char` | Privilege level (0 = Ring 0, 3 = Ring 3) |
| `gda` | `unsigned char` | Granularity/default size flag (`_16BIT` = 0x00, `_32BIT` = 0xc0) |

**Return value:** None

**Processing:**

1. Divide the selector value by 8 to convert it to an index: `n /= 8`
2. Split the base address into 3 fields and store them:
   - `base_l` = lower 16 bits
   - `base_m` = bits 16-23
   - `base_h` = bits 24-31
3. Split the limit into 2 fields and store them:
   - `limit_l` = lower 16 bits
   - `limit_h` = upper 4 bits + `gda` flag
4. Combine the DPL into the type field: `type | (dpl << 5)`

**Caller:** `main()`

**Notes:**
- Assumes the `type` field includes the Present bit (bit 7). `ST_CODE` = 0x9a already has P=1 set.
- The DPL is stored in bits 5-6 of `type`: `type | (dpl << 5)`

---

### dump_gdt

```c
void dump_gdt(void);
```

**Summary:** Prints debug output for all 32 GDT entries.

**Arguments:** None

**Return value:** None

**Processing:**

1. From `gdt[0]` to `gdt[31]`, display each entry's base address, limit, and type with `printf`

**Caller:** Unused (for debugging)

**Notes:**
- Because it runs on the host, it uses `printf` (libc).

---

### gen_asm

```c
void gen_asm(void);
```

**Summary:** Outputs the binary data of the GDT as an assembly source file (`table.s`).

**Arguments:** None

**Return value:** None

**Processing:**

1. Open `table.s` in write mode
2. Output a header comment and assembly directives:
   - `.code16` (16-bit code)
   - `.text` section
   - `.globl start` (entry point)
3. Loop over 256 bytes (32 entries x 8 bytes) of GDT data:
   - Output every 8 bytes in `.byte 0xNN, 0xNN, ...` format
4. Pad the file to 4096 bytes with `.org 4096`
5. Close the file

**Caller:** `main()`

**Notes:**
- Only the GDT is output. The IDT is not included (the IDT is set up dynamically at kernel startup in `386.c` / `interrupt.c`).
- Due to `.org 4096`, the generated binary is exactly 4KB. This corresponds to placement starting from memory address `AL_GDT` (0x2000).

---

### main

```c
int main(void);
```

**Summary:** Initializes the GDT entries and generates the assembly source.

**Arguments:** None

**Return value:** Implicitly 0 (no return statement)

**Processing:**

Sets the following GDT entries with `set_gdt()`:

| Selector | Base | Limit | Type | DPL | Bit width | Description |
|----------|--------|----------|--------|-----|----------|------|
| `0x08` | `0x3000` | `0xffff` | `ST_CODE` | 0 | 16 | 16-bit kernel code (AL_KERNEL16) |
| `0x10` | `0xb8000` | `0xffff` | `ST_DATA` | 0 | 16 | 16-bit kernel data (VGA VRAM) |
| `0x18` | `AL_KERNEL16` | `0x0` | `ST_STACK` | 0 | 16 | 16-bit kernel stack |
| `SEL_K32_C` (0x20) | `0x0` | `0xfffff` | `ST_CODE` | 0 | 32 | 32-bit kernel code |
| `SEL_K32_D` (0x28) | `0x0` | `0xfffff` | `ST_DATA` | 0 | 32 | 32-bit kernel data |
| `SEL_K32_S` (0x30) | `0x0` | `0x0` | `ST_STACK` | 0 | 32 | 32-bit kernel stack |
| `SEL_U32_C` (0x58) | `0x0` | `0xfffff` | `ST_CODE` | 3 | 32 | 32-bit user code |
| `SEL_U32_D` (0x60) | `0x0` | `0xfffff` | `ST_DATA` | 3 | 32 | 32-bit user data |
| `SEL_U32_S` (0x68) | `0x0` | `0x0` | `ST_STACK` | 3 | 32 | 32-bit user stack |

After setting them, it calls `gen_asm()` to generate the assembly source.

**Caller:** Build system (Makefile)

**Notes:**
- The TSS entries (`SEL_TSS0`, `SEL_TSS1`, `SEL_TSS_DUMMY0`, `SEL_TSS_DUMMY1`) and the syscall gate (`SEL_SYSCALL`) are not set in genasm.c. These are set dynamically at kernel startup by `set_gdt()` / `set_gate()` in `386.c`.
- The base address of the 16-bit data segment (0x10) is set to `0xb8000` (VGA text VRAM). This is to access VGA directly from 16-bit mode.
- The 32-bit segments are set up with a flat model (base 0, limit 0xFFFFF × 4KB = 4GB).

## Supplementary Notes

### Build Flow

```
genasm.c → (host compile) → genasm → (run) → table.s → (assemble) → table.o
```

1. Compile `genasm.c` with the host gcc
2. Run the generated `genasm` executable binary
3. `table.s` is generated (the GDT binary data written as `.byte` directives)
4. Assemble `table.s` with GAS to produce `table.o`
5. `table.o` is linked into the kernel binary and placed at memory address 0x2000

### Structure of a GDT Entry

An x86 GDT segment descriptor is 8 bytes and has the following layout:

```
Bits      63       56 55  52 51  48 47       40 39       32
         +----------+------+------+----------+----------+
         | Base H   | G|D|L| Lim H|  Type    |  Base M  |
         +----------+------+------+----------+----------+
Bits      31       16 15        0
         +----------+----------+
         | Base L   | Limit L  |
         +----------+----------+
```

- G (Granularity): 0 = byte granularity, 1 = 4KB granularity
- D/B (Default): 0 = 16-bit, 1 = 32-bit
- Type: P (Present) + DPL + S + type bits
