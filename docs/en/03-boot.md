# Boot and Build

This document explains the flow from power-on until C's `main()` is called, and the build mechanism that supports it.
The files covered are `i386/boot/boot.s`, `i386/start.s`, `i386/kernel.ld`, and `i386/Makefile`.

---

## 1. Overall flow

![Flow from power-on to main()](../images/en/boot-flow.svg)

CPU 1 (AP) also goes through the same `start.s` later. Because of the SIPI that CPU 0 sends,
CPU 1 does not go through boot.s and starts executing directly from 0x3000. See [smp.md](smp.md) for details.

---

## 2. Build

### 2.1 Development environment

On Ubuntu 24.04 LTS (amd64), install the following packages.

```bash
sudo apt install build-essential gcc-multilib qemu-system-x86 gdb
```

`gcc-multilib` is needed to generate 32-bit code (`-m32`) on a 64-bit OS.
In environments other than Ubuntu, such as macOS, you can build and run by installing
the same packages in a Docker `ubuntu:24.04` (linux/amd64) container.

### 2.2 Build flow

```bash
make          # build i386/i386 (the bootable image)
make clean
./run.sh      # create the floppy image and boot it in QEMU
```

`i386/Makefile` produces files in the following order.

![Files that make builds](../images/en/build-flow.svg)

An ELF file carries header information such as "which address to place it at", but the boot sector
has no ability to interpret ELF. So `objcopy -O binary` strips the headers and
produces "a byte sequence that runs as is when placed at 0x3000" (`kernel`). boot.s only has to read it
into 0x3000 as is.

### 2.3 Floppy image structure

![Floppy image structure](../images/en/floppy-layout.svg)

boot.s does not know the actual size of `kernel`; it always reads `SECTORS` (= 128) sectors = 64 KB.
If kernel grows larger than this, the tail would not be read, so `i386/Makefile`
fails the build if `kernel` exceeds `KERNEL_MAX` (= 65536) bytes.
The two values must be kept in sync by hand.

### 2.4 Linker script (kernel.ld)

![Sections laid out by kernel.ld](../images/en/kernel-layout.svg)

- `.start` is placed at 0x3000 because boot.s reads kernel into 0x3000 and
  jumps to its start (the reason for choosing 0x3000 is in §3.2)
- "User side" means the code that runs in Ring 3, namely `kernel/user.c` (the demo tasks, user.o inside libkernel.a) and
  `lib/lib.c` (libc.a). kernel.ld selects these by file name and gathers them into a single range aligned to page boundaries.
  The user stacks `user_stack[]` (proc.c) are put into this range by giving them the section name `.bss.user_stack`
- When one input section matches multiple rules, ld uses the rule written first in the script.
  For that reason, the rules for the kernel's `.text` and so on, which are written before the user side, exclude the user-side files with `EXCLUDE_FILE`
- `.user_bss` and `.bss` are placed last because `objcopy -O binary` only outputs up to
  "the last section that has contents". Their contents are all 0, so they do not need to be written to the file;
  instead, start.s fills from `__bss_start` (start of `.user_bss`) to `__bss_end` (end of `.bss`) with 0 at boot (§4.5)

---

## 3. Boot sector (boot.s)

### 3.1 State handed over by the BIOS

- The CPU is in real mode (16-bit). An address is determined by `segment × 16 + offset`
- The boot sector is placed at 0x7C00. Unless the last 2 bytes are 0x55 0xAA,
  the BIOS does not boot that sector. boot.s places these 2 bytes with `.org 510` and `.word 0xaa55`
- BIOS functions can be called with `int $0x10` (screen) and `int $0x13` (disk)

### 3.2 How the addresses are chosen

| Address | Use | Reason for this value |
|----------|------|------------------|
| 0x0000-0x04FF | Interrupt vector table, BIOS data area | Used by the BIOS. Do not touch |
| 0x0500-0x2FFF | Real-mode stack for start.s | Free area just below 0x3000 |
| 0x3000-0x12FFF | Kernel (up to 64 KB) | CPU 1 starts executing from V × 0x1000 according to the SIPI vector value V, so the entry must be placed on a 4 KB boundary. 0x3000 (V = 3) is the first candidate above the BIOS area and the stack area |
| 0x7C00 | Where the BIOS places the boot sector | A rule of the hardware (BIOS) |
| 0x70000- | Destination boot.s moves itself to | Anywhere is fine as long as it does not overlap the kernel load range. A fixed value |

### 3.3 Why it moves itself

The kernel load destination 0x3000-0x12FFF contains 0x7C00. Loading as is would
overwrite the code doing the loading (boot.s itself) with kernel data. So boot.s
first copies its own 512 bytes to 0x70000 with `rep movsb`,
moves to the copy with `ljmp $0x7000, $relocated`, and only then starts loading.

### 3.4 Reading sectors

AH=02h of `int $0x13` specifies a sector as "cylinder, head, sector (CHS)".
boot.s converts a serial number (logical sector number) N into CHS with the following formulas.
A 1.44 MB floppy has 18 sectors per track and 2 heads.

```
 cylinder = N / 36            (36 = 18 sectors × 2 heads)
 head     = (N % 36) / 18
 sector   = (N % 18) + 1      (CHS sector numbers count from 1)
```

The load destination is specified by ES:BX. BX is fixed at 0, and each time one sector is read,
ES is increased by 0x20 (= 512 / 16). This way ES:0000 always points to the location of the next 512 bytes,
and there is no need to worry about the 16-bit offset wrapping around at 64 KB.

Read errors (CF = 1) are not checked. This is because QEMU's floppy does not fail.
To handle real hardware, retries and a drive reset would be needed.

### 3.5 Jumping to start.s

Finally, `ljmp $0x0300, $0` moves to CS:IP = 0x0300:0000 (linear 0x3000).
This value is the same as the CS:IP of CPU 1 when it is started by SIPI.
Therefore, the two CPUs enter start.s in exactly the same state.

---

## 4. From real mode to protected mode (start.s)

### 4.1 Addresses in the 16-bit part

start.s is linked at 0x3000. So label values are linear addresses of 0x3000 and above.
On the other hand, the actual address in real mode is `segment × 16 + offset`.
start.s first sets DS = 0. Then a data reference `label` becomes 0 × 16 + label = label,
and the value the linker assigned is the correct address as is.
CS stays at 0x0300, but this is not a problem since all jumps in the 16-bit part are relative jumps.

### 4.2 Enabling A20

For compatibility with the 8086, bit 20 of the address is always fixed to 0 right after boot.
In this state, an access to 0x100000 (1 MB) turns into 0x000000.
start.s sets bit 1 of system control port 0x92 to remove this restriction (Fast A20).
Older PCs did the same thing via the keyboard controller (ports 0x64 / 0x60).

### 4.3 GDT

In protected mode, the value put into a segment register becomes a "selector" (a number indicating which
descriptor in the GDT). The GDT is written directly at the end of start.s.

| Selector | Contents | Base | Limit | DPL |
|---------:|------|-------:|---------:|----:|
| 0x00 | Null (unused by CPU rule) | — | — | — |
| 0x08 | Kernel code | 0 | 4 GB | 0 |
| 0x10 | Kernel data and stack | 0 | 4 GB | 0 |
| 0x18 | User code (used as 0x1B with RPL 3) | 0 | 4 GB | 3 |
| 0x20 | User data and stack (used as 0x23 with RPL 3) | 0 | 4 GB | 3 |

Every segment is a "flat model" with base 0 and limit 4 GB.
Address translation by segments effectively does nothing, and segments are used only to distinguish privilege levels (DPL).
The only thing that differs between descriptors is the access byte.

![GDT descriptor](../images/en/gdt-descriptor.svg)

The TSS descriptor is added at the stage that handles interrupts and tasks ([interrupt.md](interrupt.md)).

### 4.4 Mode switch

```asm
	movl	%cr0, %eax
	orl	$0x00000001, %eax	# CR0.PE = 1
	movl	%eax, %cr0
	ljmpl	$SEL_KCODE, $start32	# CS = 0x08, EIP = start32 (32-bit)
```

The CPU enters protected mode as soon as the PE bit of CR0 is set. However, CS
still holds the real-mode value. The following far jump loads selector 0x08
(32-bit kernel code) into CS, and from here execution continues as 32-bit code.
`ljmpl` is a far jump with a 32-bit offset
(inside 16-bit code, the operand-size prefix 0x66 is attached).

On the 32-bit side, selector 0x10 is loaded into all of DS / ES / FS / GS / SS.
From then on, addresses are linear addresses (at this point the same as physical addresses) themselves.

### 4.5 Clearing .bss and identifying the CPU

![Branching between CPU 0 and CPU 1 by cpu_num](../images/en/cpu-branch.svg)

- `cpu_num` is a variable placed inside start.s (the `.start` section) with initial value 0.
  Since it is included in the image, it is always 0 when CPU 0 first reads it.
  CPU 0 writes 1 to this variable right before waking CPU 1
- If `cpu_num` were an ordinary C global variable, it would go into `.bss`. `.bss` is
  not included in the image and is only cleared after this check, so its value is not determined at the time of the check.
  This is why it is placed in start.s
- The `.bss` range (`__bss_start`-`__bss_end`, including `.user_bss`) is defined by kernel.ld
- The initial stack values 0x7A0000 and 0x770000 are fixed values. They only need to be far enough from the kernel image
  and from each other, and they fit in QEMU's 16 MB of memory (`-m 16` in `run.sh`)

---

## 5. Memory map

The physical memory after the kernel starts running is as follows.
Addresses from 0x3000 up are the values of `nm i386/_kernel` when the current code was built.
They move when the code changes, but the order is fixed by kernel.ld.

![Physical memory map](../images/en/memory-map.svg)

- The boot-time stacks are used only until `main()` / `ap_main()` enters the first task.
  After that, the CPU runs on the per-task kernel stack (`kernel_stack[]`) ([interrupt.md §10](interrupt.md#10-entering-ring-3))
- The stack size, for both user and kernel, is 4 KB per task (`STACK_WORDS` = 1024 words, proc.c)

---

## 6. Paging

### 6.1 What it is used for

This kernel enables paging with virtual addresses equal to physical addresses (identity mapping).
It does no address translation. It uses only the protection feature.

- A Ring 3 task can touch only the user pages (`__user_start`-`__user_end`).
  Trying to read or write a kernel variable (such as `tsk[]`) causes a #PF
- Since page 0 is not mapped, an access through a NULL pointer, or a `return` from a task function
  (return address 0), also causes a #PF

For an example of the exception output, see [interrupt.md §7](interrupt.md#7-exceptions).

### 6.2 Two-level tables

![Two-level paging](../images/en/paging.svg)

One page table covers 1024 × 4 KB = 4 MB. The tables `page.c` builds are the following 3.

| Table | Range covered | Contents |
|----|------------|------|
| `low_table[0]`, `low_table[1]` | 0-8 MB (PDE 0, 1) | All pages except page 0. Only user pages have U/S = 1 |
| `lapic_table` | 0xFEC00000-0xFEFFFFFF (PDE 0x3FB) | Only the single page at 0xFEE00000. Cache disabled (PCD) |

- 8 MB was chosen because everything the kernel uses fits below CPU 0's boot-time stack (0x7A0000)
- All PDEs have U/S = 1, and whether a page is user is decided by the PTE (usable from Ring 3 only when both are 1)
- Reads and writes of the Local APIC are commands to the APIC rather than memory, so they are not cached
- The tables are in .bss, so they are all 0 at first, i.e. "not present". Only the entries to be mapped are written

### 6.3 Enabling it

```
 paging_init()     CPU 0 builds the tables, only once
 paging_enable()   each CPU, once each:
                     CR3 = page_dir
                     CR0 |= PG (bit 31)
                     CR0 &= ~(CD | NW)  (bits 30, 29)
```

Paging is a per-CPU setting, so CPU 1 also calls `paging_enable()` at the start of `ap_main()`.
The tables are shared by the two CPUs.

CD and NW are set to 0 because an AP that has received INIT starts running with the cache disabled (CD = NW = 1)
(for CPU 0, the BIOS has enabled it). In QEMU this has no effect, but on real hardware CPU 1 becomes very slow.

The kernel (Ring 0) can read and write every mapped page regardless of the U/S bit.
That is why `psnd_mbf` and the like can copy directly into a user buffer ([kernel.md §7.3](kernel.md#73-passing-data)).

---

## 7. Checking that it works

- On the screen, the BIOS messages and the boot.s banner are shown for a moment. Then
  `video_init()` clears the screen and the `main()` banner is shown
- To stop and check with GDB, boot with `./run.sh -G` and run
  `gdb i386/_kernel` in another terminal. `break start32` stops right after entering protected mode, and
  `break main` stops at the point of entering C. With the QEMU monitor's `info registers` you can check
  `CS =0008 ... CS32` and `A20=1`, and after paging is enabled, `CR0=80000011` (PG = 1)

---

## Related documents

- [interrupt.md](interrupt.md) — IDT, TSS, interrupts, system calls
- [smp.md](smp.md) — Starting CPU 1 (up to entering start.s via SIPI)
