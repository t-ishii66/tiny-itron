# sys_mpf.c / sys_mpf.h

Target files: `kernel/sys_mpf.c`, `kernel/sys_mpf.h`

## Overview

System call implementation for the fixed-size memory pool. Provides a mechanism for allocating fixed-size memory blocks, based on the Micro ITRON v4.0.0 specification.

A fixed-size memory pool is a mechanism for efficiently managing memory blocks of the same size. The block size and the number of blocks are specified when the pool is created, and block allocation and release are managed by the pool allocator (`allocation_t` in `pool.h`). If there is no free block, a task can enter the wait queue and wait until a block is released.

### Data Structure

```c
typedef struct t_mpf {
    T_LINK         wlink;      /* waiting task queue */
    ATR            mpfatr;     /* pool attribute (TA_TFIFO/TA_TPRI) */
    UINT           blkcnt;     /* number of blocks */
    UINT           blksz;      /* block size (bytes) */
    VP             mpf;        /* memory pool start pointer */
    allocation_t*  pool;       /* pool allocator management array */
    STAT           mpf_alloc;  /* whether the kernel dynamically allocated mpf */
    STAT           act;        /* created flag */
} T_MPF;
```

### Constants

- `MAX_MPFID`: 16 (`include/config.h`)

## Function Reference

### mpf_init

```c
void mpf_init(void)
```

**Summary:** Initializes all fixed-size memory pools.

**Arguments:** None

**Return value:** None

**Processing:**
1. Loop over all entries from ID 0 to `MAX_MPFID`
2. Initialize each entry's wait queue (`wlink`) as an empty doubly linked list
3. Set `act = 0`

---

### sys_cre_mpf

```c
ER sys_cre_mpf(W apic, ID mpfid, T_CMPF* pk_cmpf)
```

**Summary:** Creates a fixed-size memory pool with the specified ID.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mpfid | ID | Memory pool ID (1 ~ MAX_MPFID) |
| pk_cmpf | T_CMPF* | Creation information packet (mpfatr, blkcnt, blksz, mpf) |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_OBJ | Already created |

**Processing:**
1. ID range and existence check
2. Copy `mpfatr`, `blkcnt`, `blksz`, `mpf` from `pk_cmpf`
3. If `mpf` is NULL, dynamically allocate `blkcnt * blksz` bytes with `mem_alloc` (User pages, `mpf_alloc = 1`). It is placed in a PTE_USER region because `get_mpf` returns pointers to user tasks
4. Allocate the pool allocator management array with `kmem_alloc` (`sizeof(allocation_t) * blkcnt`). The management metadata is placed in Supervisor pages because it is used only inside the kernel
5. Initialize the pool allocator with `pool_init` (specifying the start address and the total size)
6. Creation completes with `act = 1`

---

### sys_acre_mpf

```c
ER_ID sys_acre_mpf(W apic, T_CMPF* pk_cmpf)
```

**Summary:** Creates a fixed-size memory pool with an automatically assigned ID.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| pk_cmpf | T_CMPF* | Creation information packet |

**Return value:**
| Value | Description |
|------|------|
| Positive value | Automatically assigned memory pool ID |
| E_NOID | No free ID |
| E_ID / E_OBJ | Error when delegating to `sys_cre_mpf` |

**Processing:**
1. Scan in order from ID 1 to `MAX_MPFID`, looking for a free entry with `act == 0`
2. If one is found, delegate creation to `sys_cre_mpf(apic, i, pk_cmpf)`
3. If creation succeeds, return the assigned ID. If there is no free entry, return `E_NOID`

---

### sys_del_mpf

```c
ER sys_del_mpf(W apic, ID mpfid)
```

**Summary:** Deletes a fixed-size memory pool. Waiting tasks are notified with E_DLT.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mpfid | ID | Memory pool ID |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. Notify all tasks in the wait queue with E_DLT, change them to `TTS_RDY`, and insert them into the scheduler queue
3. Release the kernel-allocated `mpf` with `mem_free` (User pages)
4. Release the pool allocator management array (`pool`) with `kmem_free` (Supervisor pages)
5. Reset the wait queue to an empty list, `act = 0`

---

### sys_get_mpf

```c
ER sys_get_mpf(W apic, ID mpfid, VP* p_blk)
```

**Summary:** Gets a fixed-size memory block (waits forever).

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mpfid | ID | Memory pool ID |
| p_blk | VP* | Destination for the obtained block pointer |

**Return value:** The return value of `sys_tget_mpf(apic, mpfid, p_blk, TMO_FEVR)`

**Processing:** Delegates to `sys_tget_mpf` with `TMO_FEVR` specified.

---

### sys_pget_mpf

```c
ER sys_pget_mpf(W apic, ID mpfid, VP* p_blk)
```

**Summary:** Gets a fixed-size memory block by polling (no wait).

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mpfid | ID | Memory pool ID |
| p_blk | VP* | Destination for the obtained block pointer |

**Return value:** The return value of `sys_tget_mpf(apic, mpfid, p_blk, TMO_POL)`

**Processing:** Delegates to `sys_tget_mpf` with `TMO_POL` (polling) specified.

---

### sys_tget_mpf

```c
ER sys_tget_mpf(W apic, ID mpfid, VP* p_blk, TMO tmout)
```

**Summary:** Gets a fixed-size memory block with a timeout.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mpfid | ID | Memory pool ID |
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
2. Attempt block allocation with `pool_alloc`
3. If allocation succeeds (not NULL), set it into `*p_blk` and return E_OK
4. If allocation fails:
   - If `TMO_POL`, return E_TMOUT
   - Save the task's `p_blk` (so that a block can be handed over on release)
   - Insert into the wait queue (FIFO order with `TA_TFIFO`, priority order otherwise)
   - Block with `sys_slp_tsk` / `sys_tslp_tsk`

---

### sys_rel_mpf

```c
ER sys_rel_mpf(W apic, ID mpfid, VP blk)
```

**Summary:** Returns a fixed-size memory block. If there is a waiting task, the block is handed over directly.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mpfid | ID | Memory pool ID |
| blk | VP | Pointer to the block being returned |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. If a waiting task exists:
   - Take out the first waiting task
   - Hand the returned block directly to the waiting task (`*(t->p_blk) = blk`)
   - Change the task to `TTS_RDY` and insert it into the scheduler queue
   - Return E_OK without calling `pool_free` (the block is transferred to the waiting task)
3. If there is no waiting task:
   - Return the block to the pool with `pool_free`
   - Return E_OK

---

### sys_ref_mpf

```c
ER sys_ref_mpf(W apic, ID mpfid, T_RMPF* pk_rmpf)
```

**Summary:** References the state of a fixed-size memory pool.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mpfid | ID | Memory pool ID |
| pk_rmpf | T_RMPF* | Destination for the reference information |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. If there is a waiting task, set its ID into `wtskid`; otherwise `TSK_NONE`
3. `fblkcnt` (number of free blocks) always returns 0

**Caveat:** The implementation of `fblkcnt` is incomplete (a comment states that an implementation of `pool_free_size()` is needed).

## Notes

- Pool management is delegated to the allocator in `pool.h` / `pool.c`. Blocks are managed with the functions `pool_init`, `pool_alloc`, and `pool_free`.
- `sys_rel_mpf` performs an optimization that hands a block directly to a waiting task, without going through the pool, when one exists. This avoids an unnecessary `pool_free` + `pool_alloc` round trip.
- `sys_pget_mpf` delegates to `sys_tget_mpf(TMO_POL)`. `sys_acre_mpf` automatically searches for a free ID and delegates to `sys_cre_mpf`.
- `fblkcnt` of `sys_ref_mpf` is not implemented (always 0). Returning an accurate number of free blocks would require implementing a `pool_free_size()` function.
