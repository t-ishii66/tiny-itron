# pool.c / pool.h / poolP.h

Target files: `kernel/pool.c`, `kernel/pool.h`, `kernel/poolP.h`

## Overview

The in-kernel memory pool manager. It manages three independent pools:

1. **Stack pool** (`stack_pool`) — for allocating Ring 3 stacks of tasks (PTE_USER pages)
2. **User memory pool** (`mem_pool`) — for allocating memory accessed by users (PTE_USER pages)
3. **Kernel memory pool** (`kmem_pool`) — for allocating kernel-internal buffers (Supervisor pages)

Each pool is managed by an array of `allocation_t` structures, and memory is allocated and freed with the first-fit method. On free, adjacent free blocks are automatically merged (coalescing).

Thread safety in the SMP environment is guaranteed by the fact that the callers of all pool operations hold `kernel_lk` (Big Kernel Lock). There is no pool-specific spinlock.

## Constants and Macros

| Constant | Defined in | Value | Description |
|------|--------|----|------|
| MAX_STACK_POOL | poolP.h | 256 | Maximum number of entries in the stack pool's allocation_t array |
| MAX_MEM_POOL | poolP.h | 256 | Maximum number of entries in the memory pool's allocation_t array |
| MAX_KMEM_POOL | poolP.h | 256 | Maximum number of entries in the kernel memory pool's allocation_t array |
| ALLOCATION_SIZE | include/stdio.h | 4096 | Allocation unit size (reference value, not used directly in pool.c) |
| MEM_FLAG_ALLOC | include/stdio.h | 0x01 | Allocated flag |
| MEM_FLAG_FREE | include/stdio.h | 0x00 | Free flag |
| MEM_ALIGN | include/stdio.h | 0xfffff000 | Memory alignment mask (4KB boundary) |
| STACK_START | i386/addr.h | 0x700000 | Stack pool start address |
| STACK_END | i386/addr.h | 0x74ffff | Stack pool end address |
| MEM_START | i386/addr.h | 0x110000 | User memory pool start address |
| MEM_END | i386/addr.h | 0x6fffff | Memory pool end address |

## Structures and Types

### allocation_t

```c
typedef struct allocation {
    B       flag;   /* MEM_FLAG_ALLOC (0x01) or MEM_FLAG_FREE (0x00) */
    VP      base;   /* start address of the block */
    UW      size;   /* size of the block (bytes) */
} allocation_t;
```

**Description:** Management information for a memory block. One is assigned to each block (free or allocated) in the pool. The pool array is terminated by an entry with `size == 0`.

Defined in: `include/stdio.h`

## Global Variables

| Variable | Type | Scope | Description |
|--------|-----|---------|------|
| `stack_pool` | `allocation_t[MAX_STACK_POOL]` | static (poolP.h) | Management array of the stack pool (256 entries) |
| `mem_pool` | `allocation_t[MAX_MEM_POOL]` | static (poolP.h) | Management array of the memory pool (256 entries) |
| `kmem_pool` | `allocation_t[MAX_KMEM_POOL]` | static (poolP.h) | Management array of the kernel memory pool (256 entries) |

## Function Reference

### pool_init

```c
ER pool_init(allocation_t* a, VP start, VP end);
```

**Overview:** Initializes a pool. Registers the specified memory range as a single free block.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `a` | `allocation_t*` | Pointer to the start of the pool management array |
| `start` | `VP` | Start address of the pool (rounded up to a 4KB boundary) |
| `end` | `VP` | End address of the pool (rounded down to a 4KB boundary) |

**Return value:** `E_OK` -- always succeeds

**Processing:**
1. Align `start` up to a 4KB boundary: `(start + ~MEM_ALIGN) & MEM_ALIGN`
2. Align `end` down to a 4KB boundary: `end & MEM_ALIGN`
3. Set the first entry of the array, `a[0]`, as a free block (base=start, size=end-start, flag=MEM_FLAG_FREE)
4. Set the second entry of the array, `a[1].size = 0`, as the terminator marker

**Called from:** `stack_init()`, `mem_init()`, `kmem_init()`

**Notes:** Due to the alignment processing, the actually usable pool size may be smaller than the specified range.

---

### pool_ins

```c
void pool_ins(allocation_t* a);
```

**Overview:** Makes space for inserting a new entry into the pool management array (shifts the array elements back by one).

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `a` | `allocation_t*` | Pointer to the insertion position |

**Return value:** None (void)

**Processing:**
1. Scan until the terminator marker (size == 0) is found
2. From the terminator marker to the position of `a`, copy each entry back by one (from back to front)
3. Space opens up at the position of `a`

**Called from:** `pool_alloc()`

**Notes:** No array overflow check is performed. Exceeding MAX_STACK_POOL / MAX_MEM_POOL causes a buffer overrun.

---

### pool_rem

```c
void pool_rem(allocation_t* a);
```

**Overview:** Removes an entry from the pool management array (shifts the array elements forward by one).

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `a` | `allocation_t*` | Pointer to the removal position |

**Return value:** None (void)

**Processing:**
1. Starting at the position of `a`, copy each following entry forward by one
2. The terminator marker (size == 0) is also copied, so the array length shrinks by one

**Called from:** `pool_free()`

**Notes:** None

---

### pool_alloc

```c
VP pool_alloc(allocation_t* a, SIZE stksz, unsigned long max_a);
```

**Overview:** Allocates a memory block from a pool (first-fit method).

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `a` | `allocation_t*` | Pointer to the start of the pool management array |
| `stksz` | `SIZE` | Requested size (bytes) |
| `max_a` | `unsigned long` | Maximum number of entries in the management array (overflow prevention) |

**Return value:**
- Base address of the allocated block (`VP`) -- success
- `NULL` -- if no free block that can be allocated was found

**Processing:**
1. Align the requested size to a 4KB boundary: `(stksz + ~MEM_ALIGN) & MEM_ALIGN`
2. Scan the array from the start (first fit)
3. When a free block (flag == MEM_FLAG_FREE) is found:
   - If it is larger than the requested size: split the block. Insert a new entry with `pool_ins()` and register the remainder as a new free block
   - If it exactly matches the requested size: allocate it as is
   - Change the flag to MEM_FLAG_ALLOC and return the base address
4. If the scan reaches max_a or reaches the terminator, return NULL

**Called from:** `stack_alloc()`, `mem_alloc()`, `kmem_alloc()`

**Notes:**
- All allocations are aligned to 4KB boundaries. Even a small-size request consumes at least 4KB.
- Because of the first-fit method, fragmentation may occur.

---

### pool_free

```c
void pool_free(allocation_t* a, VP stack);
```

**Overview:** Frees an allocated memory block and merges it with adjacent free blocks.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `a` | `allocation_t*` | Pointer to the start of the pool management array |
| `stack` | `VP` | Base address of the block to free |

**Return value:** None (void)

**Processing:**
1. Scan the array for the entry with `base == stack`
2. If found, change the flag to MEM_FLAG_FREE
3. Forward merge: if the immediately preceding entry is free, add the size and remove the current entry with `pool_rem()`
4. Backward merge: if the immediately following entry is free, add the size and remove the following entry with `pool_rem()`
5. If not found, do nothing (the comment says "panic", but there is actually no panic handling)

**Called from:** `stack_free()`, `mem_free()`, `kmem_free()`

**Notes:**
- The forward merge code is written as `pool_rem(a + 1)`, but it may possibly need to be `pool_rem(a + i)` to be correct (a bug when i > 1).

---

### pool_dump

```c
void pool_dump(allocation_t* a);
```

**Overview:** Prints the state of a pool for debugging.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `a` | `allocation_t*` | Pointer to the start of the pool management array |

**Return value:** None (void)

**Processing:**
1. Print a separator line with printk
2. Scan the array and print each entry's index, base, size, and flag with printk
3. End at the terminator marker (size == 0)

**Called from:** `stack_dump()`, `mem_dump()`, `kmem_dump()`. Called for debugging purposes.

**Notes:** None

---

### stack_init

```c
ER stack_init(VP start, VP end);
```

**Overview:** Initializes the stack pool.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `start` | `VP` | Stack pool start address (STACK_START = 0x700000) |
| `end` | `VP` | Stack pool end address (STACK_END = 0x74ffff) |

**Return value:** `E_OK` -- success

**Processing:** Calls `pool_init(stack_pool, start, end)`.

**Called from:** `itron_init()` (kernel/kernel.c)

**Notes:** None

---

### stack_alloc

```c
VP stack_alloc(SIZE stksz);
```

**Overview:** Allocates memory from the stack pool.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `stksz` | `SIZE` | Requested stack size (bytes) |

**Return value:**
- Base address of the allocated block -- success
- `NULL` -- allocation failure

**Processing:** Calls `pool_alloc(stack_pool, stksz, MAX_STACK_POOL)`.

**Precondition:** caller holds `kernel_lk`

**Called from:** `proc_create()` (i386/proc.c), `first_task()` (kernel/user.c) -- stack allocation at task creation

**Notes:**
- The returned address is the **base (start)** address of the block. Because the x86 stack grows downward, `base + stksz` (the end of the block) must be used as the stack pointer.
- This is handled properly inside proc_create (in the past there was a bug where base was used directly).

---

### stack_free

```c
void stack_free(VP stk);
```

**Overview:** Frees memory of the stack pool.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `stk` | `VP` | Base address of the block to free |

**Return value:** None (void)

**Processing:** Calls `pool_free(stack_pool, stk)`.

**Precondition:** caller holds `kernel_lk`

**Called from:** At task deletion

**Notes:** None

---

### stack_dump

```c
void stack_dump(void);
```

**Overview:** Prints the state of the stack pool for debugging.

**Arguments:** None

**Return value:** None (void)

**Processing:** Calls `pool_dump(stack_pool)`.

**Called from:** For debugging purposes

**Notes:** None

---

### mem_init

```c
ER mem_init(VP start, VP end);
```

**Overview:** Initializes the general-purpose memory pool.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `start` | `VP` | Memory pool start address (MEM_START = 0x110000) |
| `end` | `VP` | Memory pool end address (MEM_END = 0x6fffff) |

**Return value:** `E_OK` -- success

**Processing:** Calls `pool_init(mem_pool, start, end)`.

**Called from:** `itron_init()` (kernel/kernel.c)

**Notes:** None

---

### mem_alloc

```c
VP mem_alloc(SIZE stksz);
```

**Overview:** Allocates memory from the user memory pool (PTE_USER pages). Used to allocate memory accessed by user tasks (MPF blocks, MPL pool areas).

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `stksz` | `SIZE` | Requested size (bytes) |

**Return value:**
- Base address of the allocated block -- success
- `NULL` -- allocation failure

**Processing:** Calls `pool_alloc(mem_pool, stksz, MAX_MEM_POOL)`.

**Precondition:** caller holds `kernel_lk`

**Called from:** `sys_cre_mpf` (block area), `sys_cre_mpl` (pool area) — allocation of memory returned to user tasks

**Notes:** None

---

### mem_free

```c
void mem_free(VP stk);
```

**Overview:** Frees memory of the user memory pool (PTE_USER pages).

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `stk` | `VP` | Base address of the block to free |

**Return value:** None (void)

**Processing:** Calls `pool_free(mem_pool, stk)`.

**Precondition:** caller holds `kernel_lk`

**Called from:** `sys_del_mpf` (block area), `sys_del_mpl` (pool area)

**Notes:** None

---

### mem_dump

```c
void mem_dump(void);
```

**Overview:** Prints the state of the general-purpose memory pool for debugging.

**Arguments:** None

**Return value:** None (void)

**Processing:** Calls `pool_dump(mem_pool)`.

**Called from:** For debugging purposes

**Notes:** None

---

### kmem_init

```c
ER kmem_init(VP start, VP end);
```

**Overview:** Initializes the kernel-only memory pool. This pool is placed in Supervisor pages (`_user_data_end` to `MEM_START`) and cannot be accessed by Ring 3 user tasks.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `start` | `VP` | Pool start address (`&_user_data_end`, rounded up to a 4KB boundary → 0x20000) |
| `end` | `VP` | Pool end address (`MEM_START` = 0x110000) |

**Return value:** `E_OK` -- success

**Processing:** Calls `pool_init(kmem_pool, start, end)`.

**Called from:** `itron_init()` (kernel/kernel.c)

**Notes:** None

---

### kmem_alloc

```c
VP kmem_alloc(SIZE size);
```

**Overview:** Allocates memory from the kernel-only memory pool.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `size` | `SIZE` | Requested size (bytes) |

**Return value:**
- Base address of the allocated block -- success
- `NULL` -- allocation failure

**Processing:** Calls `pool_alloc(kmem_pool, size, MAX_KMEM_POOL)`.

**Called from:** `sys_cre_dtq`, `sys_cre_mbf`, `sys_cre_mbx`, `sys_cre_mpf`, `sys_cre_mpl` — allocation of kernel-internal buffers

**Notes:** Assumes the caller holds `kernel_lk`. It has no spinlock of its own.

---

### kmem_free

```c
void kmem_free(VP ptr);
```

**Overview:** Frees memory of the kernel-only memory pool.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `ptr` | `VP` | Base address of the block to free |

**Return value:** None (void)

**Processing:** Calls `pool_free(kmem_pool, ptr)`.

**Called from:** `sys_del_dtq`, `sys_del_mbf`, `sys_del_mbx`, `sys_del_mpf`, `sys_del_mpl` — freeing of kernel-internal buffers

**Notes:** Assumes the caller holds `kernel_lk`.

---

### kmem_dump

```c
void kmem_dump(void);
```

**Overview:** Prints the state of the kernel-only memory pool for debugging.

**Arguments:** None

**Return value:** None (void)

**Processing:** Calls `pool_dump(kmem_pool)`.

**Called from:** For debugging purposes

**Notes:** None

## Supplementary Notes

### Memory Pool Architecture

```
allocation_t array:
+-------+--------+------+
| flag  | base   | size |  [0] free or in use
+-------+--------+------+
| flag  | base   | size |  [1] free or in use
+-------+--------+------+
| ...   | ...    | ...  |
+-------+--------+------+
| -     | -      | 0    |  [n] terminator marker (size=0)
+-------+--------+------+
```

### Memory Layout

| Pool | Start | End | Size | Page attribute | Purpose |
|--------|------|------|--------|-----------|------|
| Kernel memory pool | 0x20000 | 0x110000 | About 960KB | Supervisor | Kernel-internal buffers (DTQ, MBF, MBX, management metadata) |
| User memory pool | 0x110000 | 0x6fffff | About 6MB | User (PTE_USER) | User-accessible memory (MPF blocks, MPL pools) |
| Stack pool | 0x700000 | 0x74ffff | About 320KB | User (PTE_USER) | Allocation of task stacks |

### SMP Safety

All pool operation functions (`stack_alloc`/`stack_free`, `mem_alloc`/`mem_free`, `kmem_alloc`/`kmem_free`) assume that the caller holds `kernel_lk` (Big Kernel Lock). There is no pool-specific spinlock.
