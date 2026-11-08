# sys_mpl.c / sys_mpl.h

Target files: `kernel/sys_mpl.c`, `kernel/sys_mpl.h`

## Overview

System call implementation for the variable-size memory pool. Provides a mechanism for allocating memory blocks of arbitrary size, based on the Micro ITRON v4.0.0 specification.

Unlike the fixed-size memory pool (`sys_mpf`), a variable-size memory pool can allocate memory blocks of a different size for each request. Internally it uses an `allocation_t` array (up to `MAX_MPL_POOL = 64` entries) and manages free space with the pool allocator.

### Data Structure

```c
#define MAX_MPL_POOL  64

typedef struct t_mpl {
    T_LINK         wlink;      /* waiting task queue */
    ATR            mplatr;     /* pool attribute (TA_TFIFO/TA_TPRI) */
    SIZE           mplsz;      /* total pool size (bytes) */
    VP             mpl;        /* memory pool start pointer */
    allocation_t*  pool;       /* pool allocator management array */
    STAT           mpl_alloc;  /* whether the kernel dynamically allocated mpl */
    STAT           act;        /* created flag */
} T_MPL;
```

### Constants

- `MAX_MPLID`: 16 (`include/config.h`)
- `MAX_MPL_POOL`: 64 (`kernel/types.h`) -- maximum number of pool allocator entries

## Function Reference

### mpl_init

```c
void mpl_init(void)
```

**Summary:** Initializes all variable-size memory pools.

**Arguments:** None

**Return value:** None

**Processing:**
1. Loop over all entries from ID 1 to `MAX_MPLID - 1` (the loop condition is `i < MAX_MPLID`)
2. Initialize each entry's wait queue (`wlink`) as an empty doubly linked list
3. Set `act = 0`

---

### sys_cre_mpl

```c
ER sys_cre_mpl(W apic, ID mplid, T_CMPL* pk_cmpl)
```

**Summary:** Creates a variable-size memory pool with the specified ID.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mplid | ID | Memory pool ID (1 ~ MAX_MPLID) |
| pk_cmpl | T_CMPL* | Creation information packet (mplatr, mplsz, mpl) |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_OBJ | Already created |

**Processing:**
1. ID range and existence check
2. Copy `mplatr`, `mplsz`, `mpl` from `pk_cmpl`
3. If `mpl` is NULL, dynamically allocate `mplsz` bytes with `mem_alloc` (User pages, `mpl_alloc = 1`). It is placed in a PTE_USER region because `get_mpl` returns pointers to user tasks
4. Allocate the pool allocator management array with `kmem_alloc` (`MAX_MPL_POOL * sizeof(allocation_t)`). The management metadata is placed in Supervisor pages because it is used only inside the kernel
5. Initialize the pool allocator with `pool_init` (specifying the start address and the end address `mpl + mplsz`)
6. Creation completes with `act = 1`

---

### sys_acre_mpl

```c
ER sys_acre_mpl(W apic, T_CMPL* pk_cmpl)
```

**Summary:** Creates a variable-size memory pool with an automatically assigned ID.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| pk_cmpl | T_CMPL* | Creation information packet |

**Return value:**
| Value | Description |
|------|------|
| Positive value | Automatically assigned memory pool ID |
| E_NOID | No free ID |
| E_ID / E_OBJ | Error when delegating to `sys_cre_mpl` |

**Processing:**
1. Scan in order from ID 1 to `MAX_MPLID`, looking for a free entry with `act == 0`
2. If one is found, delegate creation to `sys_cre_mpl(apic, i, pk_cmpl)`
3. If creation succeeds, return the assigned ID. If there is no free entry, return `E_NOID`

---

### sys_del_mpl

```c
ER sys_del_mpl(W apic, ID mplid)
```

**Summary:** Deletes a variable-size memory pool. Waiting tasks are notified with E_DLT.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mplid | ID | Memory pool ID |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. Notify all tasks in the wait queue with E_DLT, change them to `TTS_RDY`, and insert them into the scheduler queue
3. Release the kernel-allocated `mpl` with `mem_free` (User pages)
4. Release the pool allocator management array (`pool`) with `kmem_free` (Supervisor pages)
5. Reset the wait queue to an empty list, `act = 0`

---

### sys_get_mpl

```c
ER sys_get_mpl(W apic, ID mplid, UINT blksz, VP* p_blk)
```

**Summary:** Gets a variable-size memory block (waits forever).

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mplid | ID | Memory pool ID |
| blksz | UINT | Requested block size (bytes) |
| p_blk | VP* | Destination for the obtained block pointer |

**Return value:** The return value of `sys_tget_mpl(apic, mplid, blksz, p_blk, TMO_FEVR)`

**Processing:** Delegates to `sys_tget_mpl` with `TMO_FEVR` specified.

---

### sys_pget_mpl

```c
ER sys_pget_mpl(W apic, ID mplid, UINT blksz, VP* p_blk)
```

**Summary:** Gets a variable-size memory block by polling (no wait).

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mplid | ID | Memory pool ID |
| blksz | UINT | Requested block size |
| p_blk | VP* | Destination for the obtained block pointer |

**Return value:** The return value of `sys_tget_mpl(apic, mplid, blksz, p_blk, TMO_POL)`

**Processing:** Delegates to `sys_tget_mpl` with `TMO_POL` (polling) specified.

---

### sys_tget_mpl

```c
ER sys_tget_mpl(W apic, ID mplid, UINT blksz, VP* p_blk, TMO tmout)
```

**Summary:** Gets a variable-size memory block with a timeout.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mplid | ID | Memory pool ID |
| blksz | UINT | Requested block size |
| p_blk | VP* | Destination for the obtained block pointer |
| tmout | TMO | Timeout |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion (block obtained successfully) |
| E_ID | ID out of range |
| E_NOEXS | Object not created |
| E_TMOUT | Timeout |

**Processing:**
1. ID and existence check
2. Attempt to allocate a block of the requested size with `pool_alloc` (specifying the maximum number of entries `MAX_MPL_POOL`)
3. If allocation succeeds (not NULL), set it into `*p_blk` and return E_OK
4. If allocation fails:
   - If `TMO_POL`, return E_TMOUT
   - Insert into the wait queue (FIFO order with `TA_TFIFO`, priority order otherwise)
   - Save the task's `p_blk` and `blksz` (for re-allocation on release)
   - Block with `sys_slp_tsk` / `sys_tslp_tsk`

---

### sys_rel_mpl

```c
ER sys_rel_mpl(W apic, ID mplid, VP blk)
```

**Summary:** Returns a variable-size memory block. If a waiting task's request can be satisfied, the block is allocated to it.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mplid | ID | Memory pool ID |
| blk | VP | Pointer to the block being returned |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. Return the block to the pool with `pool_free`
3. Scan the wait queue in order from the head:
   - Attempt to allocate a block of the waiting task's requested size with `pool_alloc`
   - If allocation succeeds, hand the block pointer to the waiting task (`*(t->p_blk)`), change it to `TTS_RDY`, and insert it into the scheduler queue
   - If allocation fails, judge that the remaining tasks will fail in the same way and end the scan

---

### sys_ref_mpl

```c
ER sys_ref_mpl(W apic, ID mplid, T_RMPL* pk_rmpl)
```

**Summary:** References the state of a variable-size memory pool.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mplid | ID | Memory pool ID |
| pk_rmpl | T_RMPL* | Destination for the reference information |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. If there is a waiting task, set its ID into `wtskid`; otherwise `TSK_NONE`
3. `fmplsz` (total free size) and `fblksz` (largest free block size) always return 0

**Caveat:** The implementation of `fmplsz` and `fblksz` is incomplete (marked with the comment `/* m(..)m */`).

## Notes

- Difference from the fixed-size memory pool (`sys_mpf`): a variable-size pool can specify an arbitrary size to `pool_alloc`, so it can handle allocation requests of different sizes. However, there is an upper limit on the number of management entries (`MAX_MPL_POOL = 64`).
- `sys_rel_mpl` returns the block to the pool with `pool_free` and then tries to re-allocate to waiting tasks. Unlike the fixed-size pool's `sys_rel_mpf`, which hands the block over directly, the variable-size pool must go through `pool_alloc` because the sizes differ.
- `sys_pget_mpl` delegates to `sys_tget_mpl(TMO_POL)`. `sys_acre_mpl` automatically searches for a free ID and delegates to `sys_cre_mpl`.
- The free-size related fields of `sys_ref_mpl` (`fmplsz`, `fblksz`) are not implemented.
