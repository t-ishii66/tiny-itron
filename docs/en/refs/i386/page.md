# page.c / page.h / pageP.h

Target files: `i386/page.c`, `i386/page.h`, `i386/pageP.h`

## Overview

The i386 paging initialization module. It sets up all pages as an identity mapping (VA = PA),
and implements memory access control via the U/S (User/Supervisor) bit.

No page swapping is done. All pages are always present in physical memory (P=1).
The purpose of paging is to prevent Ring 3 from accessing the CPU stack areas, which
cannot be achieved with the GDT's flat segments (base=0, limit=4GB).

### Memory Protection Regions

| Address range | Access | Contents |
|---|---|---|
| 0x00000 – `_user_text_start` | Supervisor (RW) | Kernel code, GDT, IDT |
| `_user_text_start` – `_user_data_end` | User (RW) | .user_text + .user_data |
| `_user_data_end` – 0x10FFFF | Supervisor (RW) | Kernel memory pool (kmem_alloc) + VGA + unused |
| 0x110000 – 0x74FFFF | User (RW) | Memory pool + stack pool |
| 0x750000 – 0x7FFFFF | Supervisor (RW) | CPU stacks (CPU0/CPU1 SP, SP0, SP3) |
| 0xFEE00000 (1 page) | Supervisor (RW, PCD) | Local APIC registers (for reading the APIC ID) |

## Constants and Macros

### page.h: PTE Flags

| Constant | Value | Description |
|------|------|------|
| `PTE_PRESENT` | `0x01` | P bit: the page is present in physical memory |
| `PTE_RW` | `0x02` | R/W bit: 0=read-only, 1=readable/writable |
| `PTE_USER` | `0x04` | U/S bit: 0=Supervisor only, 1=User accessible |
| `PTE_PWT` | `0x08` | PWT bit: write-through caching |
| `PTE_PCD` | `0x10` | PCD bit: cache disabled |

### page.h: Page Size

| Constant | Value | Description |
|------|------|------|
| `PAGE_SIZE` | `4096` | Size of one page (4KB) |
| `PAGES_PER_TABLE` | `1024` | Number of entries in a page table / page directory |

### pageP.h: Memory Protection Regions

| Constant | Value | Description |
|------|------|------|
| `PAGE_TABLE_COUNT` | `2` | Number of 4MB regions to map (2 = 8MB) |
| `USER_MEM_END` | `0x750000` | End of the memory pool region (page boundary) |

`MEM_START` (`0x110000`) is defined in `addr.h` and is used in `page.c` as the start address of the User page region.

## Structures and Types

None.

## Global Variables

| Variable name | Type | Scope | Description |
|--------|------|----------|------|
| `page_dir[1024]` | `unsigned long[]` | `static` | Page directory (pointed to by CR3). 4KB aligned |
| `page_table[2][1024]` | `unsigned long[][]` | `static` | Page tables. [0] covers 0–4MB, [1] covers 4–8MB. 4KB aligned |
| `page_table_apic[1024]` | `unsigned long[]` | `static` | Page table for the APIC region. Covers 0xFEC00000–0xFEFFFFFF. 4KB aligned |

## Function Reference

### page_init

```c
void page_init(void);
```

**Summary:** Builds the page tables. Sets up identity mapping + U/S access control.

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

1. **Clear the page directory:** initialize all 1024 entries to 0 (not present)
2. **Get the linker symbols:** compute the range of the user region from `extern char _user_text_start, _user_data_end`
   - `u_start`: round `_user_text_start` down to a page boundary (`& ~0xFFF`)
   - `u_end`: round `_user_data_end` up to a page boundary (`(addr + 0xFFF) & ~0xFFF`)
3. **Build the page tables:** set up `PAGE_TABLE_COUNT` (2) page tables
   - Each entry is an identity mapping in the form `addr | flags`
   - If `addr >= u_start && addr < u_end`: `PTE_PRESENT | PTE_RW | PTE_USER` (.user_text + .user_data)
   - If `addr >= MEM_START (0x110000) && addr < USER_MEM_END (0x750000)`: `PTE_PRESENT | PTE_RW | PTE_USER` (memory pool + stack pool)
   - Otherwise: `PTE_PRESENT | PTE_RW` (Supervisor only)
4. **Set the page directory entries:** register a pointer to each page table
   - Flags: `PTE_PRESENT | PTE_RW | PTE_USER` (ANDed with the U/S on the page table side)
5. **Map the APIC region:** map one page at 0xFEE00000 (Local APIC registers)
   - Page directory index: `0xFEE00000 >> 22 = 0x3FB`
   - Page table index: `(0xFEE00000 >> 12) & 0x3FF = 0x200`
   - Flags: `PTE_PRESENT | PTE_RW | PTE_PCD` (Supervisor, cache disabled)

**Caller:** `main()` (BSP path, immediately after `all_init()`)

**Notes:**
- This function only builds the page tables; it does not enable paging. Enabling is done by `page_enable()`.
- The APIC region mapping is mandatory. Because `intr_enter`/`intr_leave` (intr.s) read `APIC_ID_REG` (0xFEE00020) on every interrupt, a #PF occurs after paging is enabled if this mapping is missing.
- Since the APIC page is MMIO, caching is disabled with `PTE_PCD`.

---

### page_get_dir

```c
unsigned long page_get_dir(void);
```

**Summary:** Returns the physical address of the page directory (the value to load into CR3).

**Arguments:** None

**Return value:** `unsigned long` -- address of the `page_dir` array

**Processing:** Returns `(unsigned long)page_dir`.

**Caller:** `page_enable()`

**Notes:** Because of the identity mapping, the linear address of the array is directly the physical address.

---

### page_enable

```c
void page_enable(void);
```

**Summary:** Loads the page directory into CR3 and sets the CR0.PG bit to enable paging.

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

1. Get the address of the page directory with `page_get_dir()`
2. Execute the following with inline assembly:
   - `movl %0, %%cr3` -- load the page directory address into CR3
   - `movl %%cr0, %%eax` -- read CR0
   - `orl $0x80000000, %%eax` -- set the PG bit (bit 31)
   - `movl %%eax, %%cr0` -- write back to CR0 (enable paging)

**Caller:** `main()` (BSP path and AP path)

**Notes:**
- Because of the identity mapping, the instructions immediately after enabling paging are also at the same virtual = physical address, so execution continues normally.
- The AP (CPU 1) shares the page tables built by the BSP. The AP does not call `page_init()`; it calls only `page_enable()`.

## Supplementary Notes

### Page Table Structure Diagram

```
CR3 → page_dir[1024]
  │
  ├── [0] → page_table[0][1024]      0x000000 – 0x3FFFFF (4MB)
  │         Supervisor(RW): 0x000000 – _user_text_start (kernel)
  │         User(RW): _user_text_start – _user_data_end (.user_text/.user_data)
  │         Supervisor(RW): _user_data_end – 0x10FFFF (kmem pool + VGA + unused)
  │         User(RW): 0x110000 – 0x3FFFFF (memory pool)
  │
  ├── [1] → page_table[1][1024]      0x400000 – 0x7FFFFF (4MB)
  │         User(RW): 0x400000 – 0x74FFFF (memory pool + stack pool)
  │         Supervisor(RW): 0x750000 – 0x7FFFFF (CPU stacks)
  │
  ├── [2..0x3FA] → 0 (not present)
  │
  ├── [0x3FB] → page_table_apic[1024]  0xFEC00000 – 0xFEFFFFFF
  │             only the single page at 0xFEE00000 is present (APIC ID register)
  │
  └── [0x3FC..0x3FF] → 0 (not present)
```

### Kernel/User Separation

Kernel code (`.text`) is placed in Supervisor pages and cannot be accessed from Ring 3.
Functions that Ring 3 user tasks need to call (syscall wrappers, register reads,
VGA writes, etc.) are placed in the `.user_text` section and mapped as User pages.
This separation is achieved by the paging U/S bit.
