# types.h / val.h

Target files: `kernel/types.h`, `kernel/val.h`

## Overview

Defines the data structures used inside the kernel and the extern declarations of their global variables. `types.h` defines the control block structures of all kernel objects (tasks, semaphores, event flags, data queues, mailboxes, mutexes, message buffers, rendezvous ports, memory pools, cyclic handlers, alarm handlers, interrupt service routines, etc.). `val.h` provides the extern declarations of these arrays, enabling data sharing between kernel modules.

## Constants and Macros

### Link Pointer → T_TSK Conversion Macros

| Macro | Definition | Description |
|--------|------|------|
| `wlink2tsk(ptr)` | `(T_TSK*)((char*)ptr - sizeof(T_LINK))` | Computes the T_TSK pointer from a wlink pointer. Because wlink in T_TSK is placed right after plink, sizeof(T_LINK) is subtracted |
| `plink2tsk(ptr)` | `(T_TSK*)(ptr)` | Computes the T_TSK pointer from a plink pointer. Because plink is the first member of T_TSK, only a cast is needed |
| `tlink2tsk(ptr)` | `(T_TSK*)((char*)ptr - 2 * sizeof(T_LINK))` | Computes the T_TSK pointer from a tlink pointer. Because tlink is placed after plink and wlink, 2 * sizeof(T_LINK) is subtracted |

### Other Constants

| Constant | Defined in | Value | Description |
|------|--------|----|------|
| MAX_MPL_POOL | types.h | 64 | Maximum number of entries in the pool array of T_MPL |

## Structures and Types

### T_LINK

```c
typedef struct link {
    struct link*    prev;
    struct link*    next;
} T_LINK;
```

**Description:** A general-purpose doubly linked list node. Widely used throughout the kernel, for the task priority queues (plink), wait queues (wlink), wait queues of synchronization objects, and so on. In the empty-list state, prev and next point to the node itself.

| Field | Type | Description |
|------------|-----|------|
| `prev` | `struct link*` | Pointer to the previous node |
| `next` | `struct link*` | Pointer to the next node |

---

### T_TIMEOUT

```c
typedef struct timeout {
    struct timeout* prev;
    struct timeout* next;
    TMO             delta;
} T_TIMEOUT;
```

**Description:** An element of the timeout chain. Managed with the delta-chain method. delta represents the time difference from the previous element, which makes it possible to manage all timeouts by decrementing only the head element.

| Field | Type | Description |
|------------|-----|------|
| `prev` | `struct timeout*` | Pointer to the previous element |
| `next` | `struct timeout*` | Pointer to the next element |
| `delta` | `TMO` (UINT) | Timeout value as a difference from the previous element |

---

### T_TSK

```c
typedef struct tsk {
    T_LINK      plink;
    T_LINK      wlink;
    T_TIMEOUT   tlink;
    ID          tskid;
    PRI         tskbpri;
    PRI         tskpri;
    proc_t*     proc;
    T_CTSK      ctsk;
    STAT        tskstat;
    UINT        actcnt;
    UINT        wupcnt;
    UINT        suscnt;
    /* event flag */
    FLGPTN*     p_flgptn;
    FLGPTN      waiptn;
    MODE        wfmode;
    /* data queue */
    VP_INT      data;
    VP_INT*     p_data;
    /* mail box */
    T_MSG**     ppk_msg;
    /* mutex */
    UINT        mtxcnt;
    /* message buffer */
    VP          msg;
    UINT        msgsz;
    /* memory pool */
    VP*         p_blk;
    UINT        blksz;
    /* rendezvous */
    RDVPTN      acpptn;
    RDVPTN      calptn;
    VP          por_msg;
    UINT        por_msgsz;
    RDVNO*      p_rdvno;
    RDVNO       rdvno;
    /* exception handler */
    TEXPTN      pndptn;
    STAT        texstat;
    T_DTEX      tex;
    /* over run handler */
    ATR         ovratr;
    FP          ovrhdr;
    OVRTIM      ovrtim;
    STAT        ovrstat;
    VP_INT      exinf;
    /* tcp/ip network */
    VP          net_data;
    VP          net_data_len;
} T_TSK;
```

**Description:** Task control block (TCB). Holds all the state information of each task managed by the kernel. In addition to the task management fields of the ITRON specification, it also includes the wait parameters for each synchronization object and exception handler information.

| Field | Type | Description |
|------------|-----|------|
| `plink` | `T_LINK` | Link node for the priority queue. Can be converted to T_TSK* with `plink2tsk()` |
| `wlink` | `T_LINK` | Link node for wait queues. Can be converted to T_TSK* with `wlink2tsk()` |
| `tlink` | `T_TIMEOUT` | Node for the timeout chain. Can be converted to T_TSK* with `tlink2tsk()` |
| `tskid` | `ID` | Task ID (1-MAX_TSKID) |
| `tskbpri` | `PRI` | Base priority (the priority specified at creation) |
| `tskpri` | `PRI` | Current priority (can change due to mutex priority inheritance) |
| `proc` | `proc_t*` | Pointer to the process structure (context information, CPU affinity, etc.) |
| `ctsk` | `T_CTSK` | Initial arguments at task creation (parameters of cre_tsk) |
| `tskstat` | `STAT` | Task state: TTS_RUN(0x01), TTS_RDY(0x02), TTS_WAI(0x04), TTS_SUS(0x08), TTS_WAS(0x0c), TTS_DMT(0x10), TTS_NON(0x00) |
| `actcnt` | `UINT` | Number of queued activation requests (up to TMAX_ACTCNT) |
| `wupcnt` | `UINT` | Number of queued wakeup requests (up to TMAX_WUPCNT) |
| `suscnt` | `UINT` | Suspension nesting count (up to TMAX_SUSCNT) |
| `p_flgptn` | `FLGPTN*` | Event flag: where to store the returned flag pattern on wait release |
| `waiptn` | `FLGPTN` | Event flag: wait flag pattern |
| `wfmode` | `MODE` | Event flag: wait mode (TWF_ANDW or TWF_ORW) |
| `data` | `VP_INT` | Data queue: data to send/receive |
| `p_data` | `VP_INT*` | Data queue: where to store the returned received data |
| `ppk_msg` | `T_MSG**` | Mailbox: where to store the received message packet |
| `mtxcnt` | `UINT` | Mutex: number of mutexes held |
| `msg` | `VP` | Message buffer: pointer to the message body |
| `msgsz` | `UINT` | Message buffer: message size |
| `p_blk` | `VP*` | Memory pool: where to store the returned allocated block |
| `blksz` | `UINT` | Memory pool: requested block size |
| `acpptn` | `RDVPTN` | Rendezvous: acceptor-side bit pattern |
| `calptn` | `RDVPTN` | Rendezvous: caller-side bit pattern |
| `por_msg` | `VP` | Rendezvous: message pointer |
| `por_msgsz` | `UINT` | Rendezvous: message size |
| `p_rdvno` | `RDVNO*` | Rendezvous: where to store the returned rendezvous number |
| `rdvno` | `RDVNO` | Rendezvous: rendezvous number (should be cleared at sched_ins) |
| `pndptn` | `TEXPTN` | Task exception: pending exception pattern |
| `texstat` | `STAT` | Task exception: state (0=dis-tex, 1=ena-tex) |
| `tex` | `T_DTEX` | Task exception: handler definition |
| `ovratr` | `ATR` | Overrun handler: attribute |
| `ovrhdr` | `FP` | Overrun handler: handler address |
| `ovrtim` | `OVRTIM` | Overrun handler: processor time |
| `ovrstat` | `STAT` | Overrun handler: state |
| `exinf` | `VP_INT` | Extended information |
| `net_data` | `VP` | TCP/IP: network data pointer |
| `net_data_len` | `VP` | TCP/IP: network data length |

---

### T_SEM

```c
typedef struct t_sem {
    T_LINK      wlink;
    ATR         sematr;
    UINT        isemcnt;
    UINT        maxsem;
    UINT        semcnt;
    STAT        act;
} T_SEM;
```

**Description:** Semaphore control block. Holds the management information for a counting semaphore.

| Field | Type | Description |
|------------|-----|------|
| `wlink` | `T_LINK` | Waiting task queue (list of tasks waiting in wai_sem) |
| `sematr` | `ATR` | Semaphore attribute (TA_TFIFO: FIFO order, TA_TPRI: priority order) |
| `isemcnt` | `UINT` | Initial count value |
| `maxsem` | `UINT` | Maximum count value |
| `semcnt` | `UINT` | Current count value |
| `act` | `STAT` | Created-state flag |

---

### T_FLG

```c
typedef struct t_flg {
    T_LINK      wlink;
    ATR         flgatr;
    FLGPTN      flgptn;
    FLGPTN      iflgptn;
    STAT        act;
} T_FLG;
```

**Description:** Event flag control block. Holds the management information for a bit-pattern-based synchronization mechanism.

| Field | Type | Description |
|------------|-----|------|
| `wlink` | `T_LINK` | Waiting task queue |
| `flgatr` | `ATR` | Flag attribute (TA_WSGL: single waiter, TA_WMUL: multiple waiters, TA_CLR: auto clear) |
| `flgptn` | `FLGPTN` | Current flag bit pattern (32bit) |
| `iflgptn` | `FLGPTN` | Initial flag pattern |
| `act` | `STAT` | Created-state flag |

---

### T_DTQ

```c
typedef struct t_dtq {
    T_LINK      wlink_w;
    T_LINK      wlink_r;
    ATR         dtqatr;
    UINT        dtqcnt;
    VP          dtq;
    STAT        act;
    STAT        dtq_alloc;
    VW          r;
    VW          w;
} T_DTQ;
```

**Description:** Data queue control block. Holds the management information for a FIFO-style data send/receive queue.

| Field | Type | Description |
|------------|-----|------|
| `wlink_w` | `T_LINK` | Send-waiting task queue (tasks waiting in snd_dtq when the queue is full) |
| `wlink_r` | `T_LINK` | Receive-waiting task queue (tasks waiting in rcv_dtq when the queue is empty) |
| `dtqatr` | `ATR` | Data queue attribute |
| `dtqcnt` | `UINT` | Number of entries in the data queue (capacity) |
| `dtq` | `VP` | Pointer to the data storage buffer |
| `act` | `STAT` | Created-state flag |
| `dtq_alloc` | `STAT` | Flag for buffer allocation by the kernel |
| `r` | `VW` | Ring buffer read position |
| `w` | `VW` | Ring buffer write position |

---

### T_MBX

```c
typedef struct t_mbx {
    T_LINK      wlink;
    ATR         mbxatr;
    PRI         maxmpri;
    VP          mprihd;
    STAT        mbx_alloc;
    STAT        act;
} T_MBX;
```

**Description:** Mailbox control block. Holds the management information for a message packet send/receive queue.

| Field | Type | Description |
|------------|-----|------|
| `wlink` | `T_LINK` | Receive-waiting task queue |
| `mbxatr` | `ATR` | Mailbox attribute (TA_MFIFO/TA_MPRI: message order) |
| `maxmpri` | `PRI` | Maximum message priority |
| `mprihd` | `VP` | Per-priority message header |
| `mbx_alloc` | `STAT` | Flag for buffer allocation by the kernel |
| `act` | `STAT` | Created-state flag |

---

### T_MTX

```c
typedef struct t_mtx {
    ID          tskid;
    T_LINK      wlink;
    ATR         mtxatr;
    PRI         ceilpri;
    W           mtxlock;
    STAT        act;
} T_MTX;
```

**Description:** Mutex control block. Holds the management information for a mutual exclusion mechanism. Supports the priority inheritance/ceiling protocols.

| Field | Type | Description |
|------------|-----|------|
| `tskid` | `ID` | ID of the task holding the lock |
| `wlink` | `T_LINK` | Waiting task queue |
| `mtxatr` | `ATR` | Mutex attribute (TA_INHERIT: priority inheritance, TA_CEILING: priority ceiling) |
| `ceilpri` | `PRI` | Ceiling priority (when TA_CEILING is used) |
| `mtxlock` | `W` | Lock parameter |
| `act` | `STAT` | Created-state flag |

---

### T_MBF

```c
typedef struct t_mbf {
    T_LINK          wlink_r;
    T_LINK          wlink_s;
    T_TSK*          wtsk;
    ATR             mbfatr;
    UINT            maxmsz;
    SIZE            mbfsz;
    VP              mbf;
    UINT            smsgcnt;
    unsigned char*  mbf_end;
    unsigned char*  mbf_r;
    unsigned char*  mbf_w;
    VP              mbf_alloc_base;
    STAT            mbf_alloc;
    STAT            act;
} T_MBF;
```

**Description:** Message buffer control block. Holds the management information for a variable-length message send/receive buffer.

| Field | Type | Description |
|------------|-----|------|
| `wlink_r` | `T_LINK` | Receive-waiting task queue |
| `wlink_s` | `T_LINK` | Send-waiting task queue |
| `wtsk` | `T_TSK*` | Pointer to the waiting task |
| `mbfatr` | `ATR` | Message buffer attribute |
| `maxmsz` | `UINT` | Maximum message size |
| `mbfsz` | `SIZE` | Total size of the buffer |
| `mbf` | `VP` | Pointer to the buffer area |
| `smsgcnt` | `UINT` | Number of stored messages |
| `mbf_end` | `unsigned char*` | Buffer end address |
| `mbf_r` | `unsigned char*` | Read pointer |
| `mbf_w` | `unsigned char*` | Write pointer |
| `mbf_alloc_base` | `VP` | Base address of the kernel-allocated buffer |
| `mbf_alloc` | `STAT` | Flag for buffer allocation by the kernel |
| `act` | `STAT` | Created-state flag |

---

### T_POR

```c
typedef struct t_por {
    T_LINK      wlink_c;
    T_LINK      wlink_a;
    ATR         poratr;
    UINT        maxcmsz;
    UINT        maxrmsz;
    UINT        rdvno;
    STAT        act;
} T_POR;
```

**Description:** Rendezvous port control block. Holds the management information for rendezvous (synchronous message communication).

| Field | Type | Description |
|------------|-----|------|
| `wlink_c` | `T_LINK` | Caller-side (cal_por) waiting task queue |
| `wlink_a` | `T_LINK` | Acceptor-side (acp_por) waiting task queue |
| `poratr` | `ATR` | Rendezvous port attribute |
| `maxcmsz` | `UINT` | Maximum size of a call message |
| `maxrmsz` | `UINT` | Maximum size of a reply message |
| `rdvno` | `UINT` | Rendezvous number |
| `act` | `STAT` | Created-state flag |

---

### T_MPF

```c
typedef struct t_mpf {
    T_LINK          wlink;
    ATR             mpfatr;
    UINT            blkcnt;
    UINT            blksz;
    VP              mpf;
    allocation_t*   pool;
    STAT            mpf_alloc;
    STAT            act;
} T_MPF;
```

**Description:** Fixed-size memory pool control block. Holds the management information for fixed-size memory blocks.

| Field | Type | Description |
|------------|-----|------|
| `wlink` | `T_LINK` | Waiting task queue (tasks waiting in get_mpf) |
| `mpfatr` | `ATR` | Memory pool attribute |
| `blkcnt` | `UINT` | Number of blocks |
| `blksz` | `UINT` | Size of one block |
| `mpf` | `VP` | Pointer to the pool area |
| `pool` | `allocation_t*` | Pointer to the allocation_t array |
| `mpf_alloc` | `STAT` | Flag for pool area allocation by the kernel |
| `act` | `STAT` | Created-state flag |

---

### T_MPL

```c
typedef struct t_mpl {
    T_LINK          wlink;
    ATR             mplatr;
    SIZE            mplsz;
    VP              mpl;
    allocation_t*   pool;
    STAT            mpl_alloc;
    STAT            act;
} T_MPL;
```

**Description:** Variable-size memory pool control block. Holds the management information for variable-size memory blocks.

| Field | Type | Description |
|------------|-----|------|
| `wlink` | `T_LINK` | Waiting task queue (tasks waiting in get_mpl) |
| `mplatr` | `ATR` | Memory pool attribute |
| `mplsz` | `SIZE` | Size of the whole pool |
| `mpl` | `VP` | Pointer to the pool area |
| `pool` | `allocation_t*` | Pointer to the allocation_t array |
| `mpl_alloc` | `STAT` | Flag for pool area allocation by the kernel |
| `act` | `STAT` | Created-state flag |

---

### T_CYC

```c
typedef struct t_cyc {
    ATR         cycatr;
    VP_INT      exinf;
    FP          cychdr;
    RELTIM      cyctim;
    RELTIM      icyctim;
    RELTIM      cycphs;
    STAT        act;
    STAT        stat;
} T_CYC;
```

**Description:** Cyclic handler control block. Holds the management information for a handler that is called at a fixed period.

| Field | Type | Description |
|------------|-----|------|
| `cycatr` | `ATR` | Cyclic handler attribute (TA_STA: start operating at creation, TA_PHS: phase specified) |
| `exinf` | `VP_INT` | Extended information |
| `cychdr` | `FP` | Handler function address |
| `cyctim` | `RELTIM` | Activation period |
| `icyctim` | `RELTIM` | Initial activation period |
| `cycphs` | `RELTIM` | Activation phase |
| `act` | `STAT` | Created-state flag |
| `stat` | `STAT` | Operating state (TCYC_STP: stopped, TCYC_STA: operating) |

---

### T_ALM

```c
typedef struct t_alm {
    ATR         almatr;
    VP_INT      exinf;
    FP          almhdr;
    STAT        almstat;
    RELTIM      almtim;
    STAT        act;
} T_ALM;
```

**Description:** Alarm handler control block. Holds the management information for a handler that is called only once after a specified time.

| Field | Type | Description |
|------------|-----|------|
| `almatr` | `ATR` | Alarm handler attribute |
| `exinf` | `VP_INT` | Extended information |
| `almhdr` | `FP` | Handler function address |
| `almstat` | `STAT` | Operating state (TALM_STP: stopped, TALM_STA: operating) |
| `almtim` | `RELTIM` | Alarm time |
| `act` | `STAT` | Created-state flag |

---

### T_ISR

```c
typedef struct t_isr {
    T_LINK      wlink;
    ATR         isratr;
    VP_INT      exinf;
    INTNO       intno;
    FP          isr;
    STAT        act;
} T_ISR;
```

**Description:** Interrupt service routine (ISR) control block.

| Field | Type | Description |
|------------|-----|------|
| `wlink` | `T_LINK` | Link node for the ISR chain (multiple ISRs can be registered for the same interrupt number) |
| `isratr` | `ATR` | ISR attribute |
| `exinf` | `VP_INT` | Extended information |
| `intno` | `INTNO` | Interrupt number |
| `isr` | `FP` | ISR function address |
| `act` | `STAT` | Created-state flag |

---

### T_INH

```c
typedef struct t_inh {
    ATR         inhatr;
    FP          inthdr;
} T_INH;
```

**Description:** Interrupt handler control block.

| Field | Type | Description |
|------------|-----|------|
| `inhatr` | `ATR` | Interrupt handler attribute |
| `inthdr` | `FP` | Handler function address |

---

### T_SVC

```c
typedef struct t_svc {
    ATR         svcatr;
    FP          svcrtn;
    STAT        act;
} T_SVC;
```

**Description:** Extended service call control block.

| Field | Type | Description |
|------------|-----|------|
| `svcatr` | `ATR` | Service call attribute |
| `svcrtn` | `FP` | Service routine function address |
| `act` | `STAT` | Created-state flag |

---

### T_EXC

```c
typedef struct t_exc {
    ATR         excatr;
    FP          exchdr;
} T_EXC;
```

**Description:** CPU exception handler control block.

| Field | Type | Description |
|------------|-----|------|
| `excatr` | `ATR` | CPU exception handler attribute |
| `exchdr` | `FP` | Handler function address |

## Global Variables

### extern Variables Declared in val.h

| Variable | Type | Defined in | Description |
|--------|-----|--------|------|
| `tsk[]` | `T_TSK` | kernel/kernel.c | Array of task control blocks |
| `tsk_pri[]` | `T_LINK` | kernel/kernel.c | Array of per-priority ready queues |
| `c_tskid[]` | `ID` | i386/proc.c | ID of the task currently running on each CPU |
| `timeout` | `T_TIMEOUT` | kernel/kernel.c | Timeout chain header |
| `sem[]` | `T_SEM` | kernel/kernel.c | Array of semaphore control blocks |
| `flg[]` | `T_FLG` | kernel/kernel.c | Array of event flag control blocks |
| `mtx[]` | `T_MTX` | kernel/kernel.c | Array of mutex control blocks |
| `por[]` | `T_POR` | kernel/kernel.c | Array of rendezvous port control blocks |
| `dtq[]` | `T_DTQ` | kernel/kernel.c | Array of data queue control blocks |
| `mbx[]` | `T_MBX` | kernel/kernel.c | Array of mailbox control blocks |
| `mbf[]` | `T_MBF` | kernel/kernel.c | Array of message buffer control blocks |
| `mpf[]` | `T_MPF` | kernel/kernel.c | Array of fixed-size memory pool control blocks |
| `mpl[]` | `T_MPL` | kernel/kernel.c | Array of variable-size memory pool control blocks |
| `system_time` | `SYSTIM` | kernel/kernel.c | System time |
| `cyc[]` | `T_CYC` | kernel/kernel.c | Array of cyclic handler control blocks |
| `alm[]` | `T_ALM` | kernel/kernel.c | Array of alarm handler control blocks |
| `dispatch_stat` | `int` | kernel/sched.c | Dispatch state |
| `cpu_stat` | `int` | kernel/sched.c | CPU lock state |
| `isr[]` | `T_ISR` | kernel/kernel.c | Array of ISR control blocks |
| `inh[]` | `T_INH` | kernel/kernel.c | Array of interrupt handler control blocks |
| `exc[]` | `T_EXC` | kernel/kernel.c | Array of CPU exception handler control blocks |
| `svc[]` | `T_SVC` | kernel/kernel.c | Array of extended service call control blocks |

## Function Reference

There are no function definitions in this file.

## Supplementary Notes

### T_TSK Memory Layout and the Link Macros

The memory layout of the T_TSK structure is as follows. The link macros depend on this layout:

```
T_TSK:
  offset 0:                    plink (T_LINK: prev, next)
  offset sizeof(T_LINK):       wlink (T_LINK: prev, next)
  offset 2*sizeof(T_LINK):     tlink (T_TIMEOUT: prev, next, delta)
  offset ...:                  tskid, tskbpri, tskpri, ...
```

- `plink2tsk(ptr)`: plink is at offset 0, so a simple cast
- `wlink2tsk(ptr)`: wlink is at offset sizeof(T_LINK), so that amount is subtracted
- `tlink2tsk(ptr)`: tlink is at offset 2*sizeof(T_LINK), so that amount is subtracted

### Task State Transitions

```
TTS_NON (not created)
  ↓ cre_tsk
TTS_DMT (dormant)
  ↓ act_tsk
TTS_RDY (ready)
  ↔ sched_do_next_tsk ↔ TTS_RUN (running)
  ↓ slp_tsk / wai_sem / ...
TTS_WAI (waiting)
  ↓ wup_tsk / sig_sem / ...
TTS_RDY
```

### Definitions of the ITRON Basic Types (itron.h)

The basic types used in val.h and types.h are defined in include/itron.h:

| Type | Underlying type | Description |
|----|------|------|
| `B` | `char` | Signed 8bit |
| `H` | `short` | Signed 16bit |
| `W` | `long` | Signed 32bit |
| `UB` | `unsigned char` | Unsigned 8bit |
| `UH` | `unsigned short` | Unsigned 16bit |
| `UW` | `unsigned long` | Unsigned 32bit |
| `VP` | `char*` | Pointer to an unknown type |
| `FP` | `void (*)()` | Function pointer |
| `INT` / `ER` / `ID` | `int` | Integer / error code / object ID |
| `ATR` / `STAT` / `MODE` | `unsigned int` | Attribute / state / mode |
| `PRI` | `int` | Priority |
| `SIZE` | `unsigned int` | Memory size |
| `TMO` | `unsigned int` | Timeout value |
| `SYSTIM` | `struct { W l; W h; }` | System time (64bit) |
| `FLGPTN` | `unsigned int` | Flag bit pattern (32bit) |
| `RDVPTN` / `RDVNO` | `unsigned int` | Rendezvous pattern / number |
| `VP_INT` | `int` | Data or pointer (32bit) |
