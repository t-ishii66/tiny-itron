# kernel.c / kernel.h

Target files: `kernel/kernel.c`, `kernel/kernel.h`

## Overview

The core module for kernel initialization. It provides `itron_init()`, which initializes all subsystems — task management, memory pools, the scheduler, synchronization objects, and so on — in one go. It also defines the global data structures used throughout the kernel (the task control block array, synchronization object arrays, the timeout management structure, etc.).

## Constants and Macros

There are no constant definitions specific to this file. Constants are obtained from the following headers:

| Constant | Defined in | Value | Description |
|------|--------|----|------|
| MAX_TSKID | include/config.h | 16 | Maximum task ID |
| TMAX_TPRI | include/config.h | 16 | Maximum task priority |
| MAX_SEMID | include/config.h | 16 | Maximum semaphore ID |
| MAX_FLGID | include/config.h | 16 | Maximum event flag ID |
| MAX_DTQID | include/config.h | 16 | Maximum data queue ID |
| MAX_MBXID | include/config.h | 16 | Maximum mailbox ID |
| MAX_MTXID | include/config.h | 16 | Maximum mutex ID |
| MAX_PORID | include/config.h | 16 | Maximum rendezvous port ID |
| MAX_MBFID | include/config.h | 16 | Maximum message buffer ID |
| MAX_MPFID | include/config.h | 16 | Maximum fixed-size memory pool ID |
| MAX_MPLID | include/config.h | 16 | Maximum variable-size memory pool ID |
| MAX_CYCID | include/config.h | 16 | Maximum cyclic handler ID |
| MAX_ALMID | include/config.h | 16 | Maximum alarm handler ID |
| MAX_ISRID | include/config.h | 15 | Maximum interrupt service routine ID |
| MAX_INHID | include/config.h | 16 | Maximum interrupt handler ID |
| MAX_EXCID | include/config.h | 16 | Maximum CPU exception handler ID |
| MAX_FNCD | include/config.h | 16 | Maximum extended service call function code |
| STACK_START | i386/addr.h | 0x700000 | Stack pool start address |
| STACK_END | i386/addr.h | 0x74ffff | Stack pool end address |
| MEM_START | i386/addr.h | 0x110000 | User memory pool start address (end of the kmem pool) |
| MEM_END | i386/addr.h | 0x6fffff | Memory pool end address |

## Structures and Types

No structures are defined in this file. The types used are defined in `kernel/types.h` (T_TSK, T_LINK, T_TIMEOUT, T_SEM, T_FLG, T_DTQ, T_MBX, T_MTX, T_POR, T_MBF, T_MPF, T_MPL, T_CYC, T_ALM, T_ISR, T_INH, T_EXC, T_SVC).

## Global Variables

| Variable | Type | Size | Description |
|--------|-----|--------|------|
| `tsk` | `T_TSK[MAX_TSKID + 1]` | 17 elements | Task control block array. Index 0 is unused; 1–16 correspond to task IDs |
| `tsk_pri` | `T_LINK[TMAX_TPRI + 1]` | 17 elements | Per-priority ready queues. An array of doubly linked list headers. The index corresponds to the priority |
| `timeout` | `T_TIMEOUT` | 1 element | Header of the delta chain for timeout management |
| `sem` | `T_SEM[MAX_SEMID + 1]` | 17 elements | Semaphore control block array |
| `flg` | `T_FLG[MAX_FLGID + 1]` | 17 elements | Event flag control block array |
| `dtq` | `T_DTQ[MAX_DTQID + 1]` | 17 elements | Data queue control block array |
| `mbx` | `T_MBX[MAX_MBXID + 1]` | 17 elements | Mailbox control block array |
| `mtx` | `T_MTX[MAX_MTXID + 1]` | 17 elements | Mutex control block array |
| `por` | `T_POR[MAX_PORID + 1]` | 17 elements | Rendezvous port control block array |
| `mbf` | `T_MBF[MAX_MBFID + 1]` | 17 elements | Message buffer control block array |
| `mpf` | `T_MPF[MAX_MPFID + 1]` | 17 elements | Fixed-size memory pool control block array |
| `mpl` | `T_MPL[MAX_MPLID + 1]` | 17 elements | Variable-size memory pool control block array |
| `cyc` | `T_CYC[MAX_CYCID + 1]` | 17 elements | Cyclic handler control block array |
| `alm` | `T_ALM[MAX_ALMID + 1]` | 17 elements | Alarm handler control block array |
| `isr` | `T_ISR[MAX_ISRID + 1]` | 16 elements | Interrupt service routine control block array |
| `inh` | `T_INH[MAX_INHID + 1]` | 17 elements | Interrupt handler control block array |
| `exc` | `T_EXC[MAX_EXCID + 1]` | 17 elements | CPU exception handler control block array |
| `svc` | `T_SVC[MAX_FNCD + 1]` | 17 elements | Extended service call control block array |
| `system_time` | `SYSTIM` | 1 element | System time (l: lower 32 bits, h: upper 32 bits) |

## Function Reference

### itron_init

```c
int itron_init(void);
```

**Summary:** Initializes all kernel subsystems. Called from main().

**Arguments:** None

**Return value:** `0` (E_OK) -- always succeeds

**Processing:**

Calls the following subsystem initialization functions in order:

1. `tsk_init()` -- initializes the task control blocks (tsk[])
2. `stack_init((VP)STACK_START, (VP)STACK_END)` -- initializes the stack pool (0x700000–0x74ffff)
3. `mem_init((VP)MEM_START, (VP)MEM_END)` -- initializes the user memory pool (0x110000–0x6fffff)
4. `kmem_init((VP)&_user_data_end, (VP)MEM_START)` -- initializes the kernel memory pool (Supervisor pages, ~0x20000–0x110000)
5. `sched_init()` -- initializes the scheduler (priority queues, timeout chain)
6. `mbf_init()` -- initializes message buffers
7. `dtq_init()` -- initializes data queues
8. `sem_init()` -- initializes semaphores

**Called from:** `main()` (i386/main.c). It must be called before `proc_init()` (past bug: if proc_init came first, tsk_init overwrote tskstat and tasks were lost).

**Caveats:**
- As noted in CLAUDE.md and MEMORY.md, `itron_init()` must be called **before** `proc_init()`. If the order is reversed, `tsk_init()` clears the tskstat set by `proc_init()` to TTS_NON, causing a bug where tasks are lost permanently.
- In the current implementation, the calls to flg_init(), mbx_init(), mtx_init(), por_init(), mpf_init(), mpl_init(), cyc_init(), alm_init(), ovr_init(), isr_init(), and tim_init() are omitted. These subsystems can operate at a basic level without initialization (thanks to zero-initialization of the BSS section).

---

### bcopy

```c
void bcopy(unsigned char* from, unsigned char* to, unsigned long count);
```

**Summary:** A byte-wise memory copy utility.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `from` | `unsigned char*` | Source address |
| `to` | `unsigned char*` | Destination address |
| `count` | `unsigned long` | Number of bytes to copy |

**Return value:** None (void)

**Processing:**
A simple loop implementation that copies one byte at a time in the forward direction. Safety for overlapping regions is not considered (forward copy only).

**Called from:** Used by the various kernel modules wherever a memory copy is needed.

**Caveats:**
- If the source and destination overlap, corruption can occur depending on the copy direction (it does not have memmove-equivalent safety).

## Notes

### kernel.h

`kernel.h` is a very simple header that declares only the function prototype of `itron_init()`:

```c
int itron_init(void);
```

### Importance of Initialization Order

Initialization in `main()` must be in the following order:

1. `itron_init()` -- subsystem initialization (including zero-clearing tsk[])
2. `proc_init()` -- creates the actual tasks and sets tsk[].tskstat = TTS_RUN

If this order is reversed, `tsk_init()` overwrites the settings made by proc_init(), and the tasks end up in the TTS_NON (non-existent) state.

### extern Declarations

`kernel/val.h` provides extern declarations for the global variables defined in this file, making them accessible from other kernel modules.
