# sys_mtx.c / sys_mtx.h

Target files: `kernel/sys_mtx.c`, `kernel/sys_mtx.h`

## Overview

System call implementation for the mutex. Provides a mutual exclusion mechanism with the priority inheritance and priority ceiling protocols, based on the Micro ITRON v4.0.0 specification.

A mutex is a binary lock, and only one task can hold the lock. If a higher-priority task starts waiting for the lock while it is held, the priority inheritance protocol raises the current priority of the holding task. When the lock is released, if the task holds no other mutex, it returns to its base priority (`tskbpri`).

### Data Structure

```c
typedef struct t_mtx {
    ID        tskid;      /* ID of the task holding the lock */
    T_LINK    wlink;      /* queue of tasks waiting for the lock */
    ATR       mtxatr;     /* mutex attribute (TA_TFIFO/TA_TPRI, TA_INHERIT/TA_CEILING) */
    PRI       ceilpri;    /* ceiling priority (with TA_CEILING) */
    W         mtxlock;    /* lock state (0=released, 1=locked) */
    STAT      act;        /* created flag */
} T_MTX;
```

Relevant fields of the task structure:
- `tsk[].mtxcnt`: number of mutexes held
- `tsk[].tskbpri`: base priority (priority before acquiring a mutex)
- `tsk[].tskpri`: current priority (changes with priority inheritance)

### Constants

- `MAX_MTXID`: 16 (`include/config.h`)

## Function Reference

### mtx_init

```c
void mtx_init(void)
```

**Summary:** Initializes all mutexes.

**Arguments:** None

**Return value:** None

**Processing:**
1. Loop over all entries from ID 1 to `MAX_MTXID - 1` (the loop condition is `i < MAX_MTXID`)
2. Initialize each entry's wait queue (`wlink`) as an empty doubly linked list
3. Set the `act` flag to 0 (not created)

---

### sys_cre_mtx

```c
ER sys_cre_mtx(W apic, ID mtxid, T_CMTX* pk_cmtx)
```

**Summary:** Creates a mutex with the specified ID.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mtxid | ID | Mutex ID (1 ~ MAX_MTXID) |
| pk_cmtx | T_CMTX* | Creation information packet (mtxatr, ceilpri) |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_OBJ | Already created |

**Processing:**
1. ID range check
2. Existing object check
3. Copy `mtxatr`, `ceilpri` from `pk_cmtx`
4. Creation completes with `act = 1`

**Caveat:** An explicit `return E_OK` is missing (the return value is compiler-dependent).

---

### sys_acre_mtx

```c
ER_ID sys_acre_mtx(W apic, T_CMTX* pk_cmtx)
```

**Summary:** Creates a mutex with an automatically assigned ID.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| pk_cmtx | T_CMTX* | Creation information packet |

**Return value:** Undefined (not implemented)

**Processing:** Not implemented. The function body is empty.

---

### sys_del_mtx

```c
ER sys_del_mtx(W apic, ID mtxid)
```

**Summary:** Deletes a mutex. Waiting tasks are notified with E_DLT.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mtxid | ID | Mutex ID |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. Loop over all tasks in the wait queue:
   - Change the task state to `TTS_RDY`
   - Set `E_DLT` into the return value register (`proc->reg[EAX]`)
   - Insert into the scheduler queue
3. Deletion completes with `act = 0`

**Caveat:** Restoring the priority of the lock-holding task is written as a comment but is not implemented.

---

### sys_loc_mtx

```c
ER sys_loc_mtx(W apic, ID mtxid)
```

**Summary:** Locks a mutex (waits forever).

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mtxid | ID | Mutex ID |

**Return value:** The return value of `sys_tloc_mtx(apic, mtxid, TMO_FEVR)`

**Processing:** Delegates to `sys_tloc_mtx` with `TMO_FEVR` specified.

---

### sys_ploc_mtx

```c
ER sys_ploc_mtx(W apic, ID mtxid)
```

**Summary:** Locks a mutex by polling (no wait).

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mtxid | ID | Mutex ID |

**Return value:** Undefined (not implemented)

**Processing:** Not implemented. The function body is empty.

---

### sys_tloc_mtx

```c
ER sys_tloc_mtx(W apic, ID mtxid, TMO tmout)
```

**Summary:** Locks a mutex with a timeout. Executes the priority inheritance protocol.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mtxid | ID | Mutex ID |
| tmout | TMO | Timeout (TMO_POL/TMO_FEVR/positive value) |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion (lock acquired successfully) |
| E_ID | ID out of range |
| E_NOEXS | Object not created |
| E_ILUSE | The invoking task already holds the lock / ceiling priority violation |
| E_TMOUT | Timeout (with TMO_POL) |

**Processing:**
1. ID and existence check
2. If the mutex is not locked (`mtxlock == 0`):
   - Set `mtxlock = 1`
   - Increment the calling task's `mtxcnt`
   - Return E_OK
3. If the invoking task already holds the lock, return E_ILUSE
4. With the `TA_CEILING` attribute, if the calling task's base priority is lower than the ceiling priority (`ceilpri`) (numerically larger), return E_ILUSE
5. If `TMO_POL`, return E_TMOUT
6. Insert into the wait queue (FIFO order with `TA_TFIFO`, priority order otherwise)
7. **Priority inheritance**: if the priority of the lock-holding task is lower than that of the waiting task (numerically larger):
   - Raise the holding task's `tskpri` to the waiting task's priority
   - Remove the holding task from the scheduler queue and re-insert it with the new priority
8. If `TMO_FEVR`, block with `sys_slp_tsk`; if a positive value, block with a timeout using `sys_tslp_tsk`

**Caveat:** The priority inheritance condition is `holder->tskpri > waiter->tskpri` (in ITRON a smaller number means higher priority, so a holding task with a larger number = lower priority is raised).

---

### sys_unl_mtx

```c
ER sys_unl_mtx(W apic, ID mtxid)
```

**Summary:** Releases the lock on a mutex. If there is a waiting task, ownership of the lock is transferred.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mtxid | ID | Mutex ID |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |
| E_ILUSE | Not locked |

**Processing:**
1. ID and existence check
2. If `mtxlock == 0` (not locked), return E_ILUSE
3. If there is a waiting task in the wait queue:
   - Transfer lock ownership to the first task (`mtxlock = 1`, update `tskid`)
   - Increment the waiting task's `mtxcnt`
   - Remove it from the wait queue
4. Decrement the releasing task's `mtxcnt`
5. If `mtxcnt` is 0 (holds no other mutex):
   - If the base priority (`tskbpri`) and the current priority (`tskpri`) differ, return to the base priority
   - Remove from the scheduler queue and re-insert with the base priority

---

### sys_ref_mtx

```c
ER sys_ref_mtx(W apic, ID mtxid, T_RMTX* pk_rmtx)
```

**Summary:** References the state of a mutex.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mtxid | ID | Mutex ID |
| pk_rmtx | T_RMTX* | Destination for the reference information |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. If there is a lock-holding task, set its ID into `htskid`; otherwise `TSK_NONE`
3. If there is a waiting task, set its ID into `wtskid`; otherwise `TSK_NONE`

**Caveat:** There is a potential bug in the waiting-task check code (the `wlink` variable is used in `wlink2tsk(wlink)` while still uninitialized).

## Notes

- Priority inheritance protocol: if the priority of a task that starts waiting for a mutex lock is higher than the priority of the lock-holding task, the holding task's current priority is temporarily raised. This mitigates the priority inversion problem.
- `TA_CEILING` (priority ceiling protocol): only tasks with a priority lower than the ceiling priority (`ceilpri`) specified at creation can lock it. If a task exceeding the ceiling priority calls `tloc_mtx`, E_ILUSE is returned.
- Managing multiple mutexes with `mtxcnt`: if a task holds multiple mutexes, it does not return to its base priority until it has released all of them.
- `sys_ploc_mtx` and `sys_acre_mtx` are not implemented.
