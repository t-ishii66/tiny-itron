# include/types.h - ITRON Standard Data Structure Definitions

## Overview

Defines the packets (data structures) used by the service calls of the Micro ITRON v4.0.0 specification.
It is `#include`d from the end of `itron.h`.

It defines all 38 structures and the byte-order conversion macros for i386.

## Task Management

### T_CTSK - Task Creation Information Packet

Task creation information passed to `cre_tsk` / `acre_tsk`.

```c
typedef struct t_ctsk {
    ATR     tskatr;     /* Task attribute */
    VP_INT  exinf;      /* Task extended information */
    FP      task;       /* Task start address */
    PRI     itskpri;    /* Task initial priority */
    SIZE    stksz;      /* Task stack size */
    VP      stk;        /* Task stack pointer */
} T_CTSK;
```

| Field | Type | Description |
|------------|------|------|
| `tskatr` | `ATR` | Task attribute (TA_HLNG, TA_ACT, etc.) |
| `exinf` | `VP_INT` | Task extended information (user-defined) |
| `task` | `FP` | Task start function address |
| `itskpri` | `PRI` | Initial priority (1=highest, 16=lowest) |
| `stksz` | `SIZE` | Stack size (bytes) |
| `stk` | `VP` | Stack area pointer (NULL for automatic allocation) |

### T_RTSK - Task State Reference Packet

Task state information returned by `ref_tsk`.

```c
typedef struct t_rtsk {
    STAT    tskstat;    /* Task state */
    PRI     tskpri;     /* Task current priority */
    PRI     tskbpri;    /* Task base priority */
    STAT    tskwait;    /* Wait factor */
    ID      wobjid;     /* Waiting object ID */
    TMO     lefttmo;    /* Remaining time until timeout */
    UINT    actcnt;     /* Activation request queuing count */
    UINT    wupcnt;     /* Wakeup request queuing count */
    UINT    suscnt;     /* Suspension nesting count */
} T_RTSK;
```

| Field | Type | Description |
|------------|------|------|
| `tskstat` | `STAT` | Task state (TTS_RUN, TTS_RDY, etc.) |
| `tskpri` | `PRI` | Current priority (changes due to mutexes, etc.) |
| `tskbpri` | `PRI` | Base priority (set by chg_pri) |
| `tskwait` | `STAT` | Wait factor (TTW_SLP, TTW_SEM, etc.) |
| `wobjid` | `ID` | ID of the object being waited on |
| `lefttmo` | `TMO` | Remaining time until timeout |
| `actcnt` | `UINT` | Activation request queuing count |
| `wupcnt` | `UINT` | Wakeup request queuing count |
| `suscnt` | `UINT` | Suspension nesting count |

### T_RTST - Task State Reference Packet (Simplified)

Simplified task state information returned by `ref_tst`.

```c
typedef struct t_rtst {
    STAT    tskstat;    /* Task state */
    STAT    tskwait;    /* Wait factor */
} T_RTST;
```

| Field | Type | Description |
|------------|------|------|
| `tskstat` | `STAT` | Task state |
| `tskwait` | `STAT` | Wait factor |

## Task Exception Handling

### T_DTEX - Task Exception Handling Routine Definition Packet

Task exception handling routine definition information passed to `def_tex`.

```c
typedef struct t_dtex {
    ATR     texatr;     /* Task exception handling routine attribute */
    FP      texrtn;     /* Task exception handling routine start address */
    VP_INT  exinf;      /* Extended information */
} T_DTEX;
```

| Field | Type | Description |
|------------|------|------|
| `texatr` | `ATR` | Task exception handling routine attribute |
| `texrtn` | `FP` | Task exception handling routine start address |
| `exinf` | `VP_INT` | Extended information |

### T_RTEX - Task Exception Handling State Reference Packet

Task exception handling state information returned by `ref_tex`.

```c
typedef struct t_rtex {
    STAT    texstat;    /* Task exception handling state */
    TEXPTN  pndptn;     /* Pending exception factors */
} T_RTEX;
```

| Field | Type | Description |
|------------|------|------|
| `texstat` | `STAT` | Task exception handling state (TTEX_ENA/TTEX_DIS) |
| `pndptn` | `TEXPTN` | Pending exception factor bit pattern |

## Semaphores

### T_CSEM - Semaphore Creation Information Packet

Semaphore creation information passed to `cre_sem` / `acre_sem`.

```c
typedef struct t_csem {
    ATR     sematr;     /* Semaphore attribute */
    UINT    isemcnt;    /* Semaphore initial resource count */
    UINT    maxsem;     /* Semaphore maximum resource count */
} T_CSEM;
```

| Field | Type | Description |
|------------|------|------|
| `sematr` | `ATR` | Semaphore attribute (TA_TFIFO/TA_TPRI) |
| `isemcnt` | `UINT` | Initial resource count |
| `maxsem` | `UINT` | Maximum resource count (upper limit: TMAX_MAXSEM=65535) |

### T_RSEM - Semaphore State Reference Packet

Semaphore state information returned by `ref_sem`.

```c
typedef struct t_rsem {
    ID      wtskid;     /* Waiting task ID (head of wait queue) */
    UINT    semcnt;     /* Current resource count */
} T_RSEM;
```

| Field | Type | Description |
|------------|------|------|
| `wtskid` | `ID` | Task ID at the head of the wait queue (TSK_NONE=no waiting task) |
| `semcnt` | `UINT` | Current semaphore resource count |

## Event Flags

### T_CFLG - Event Flag Creation Information Packet

Event flag creation information passed to `cre_flg` / `acre_flg`.

```c
typedef struct t_cflg {
    ATR     flgatr;     /* Event flag attribute */
    FLGPTN  iflgptn;    /* Event flag initial bit pattern */
} T_CFLG;
```

| Field | Type | Description |
|------------|------|------|
| `flgatr` | `ATR` | Event flag attribute (TA_WSGL/TA_WMUL, TA_CLR) |
| `iflgptn` | `FLGPTN` | Initial bit pattern (32 bits) |

### T_RFLG - Event Flag State Reference Packet

Event flag state information returned by `ref_flg`.

```c
typedef struct t_rflg {
    ID      wtskid;     /* Waiting task ID (head of wait queue) */
    FLGPTN  flgptn;     /* Current bit pattern */
} T_RFLG;
```

| Field | Type | Description |
|------------|------|------|
| `wtskid` | `ID` | Task ID at the head of the wait queue |
| `flgptn` | `FLGPTN` | Current bit pattern |

## Data Queues

### T_CDTQ - Data Queue Creation Information Packet

Data queue creation information passed to `cre_dtq` / `acre_dtq`.

```c
typedef struct t_cdtq {
    ATR     dtqatr;     /* Data queue attribute */
    UINT    dtqcnt;     /* Number of data elements */
    VP      dtq;        /* Start address of data queue area */
} T_CDTQ;
```

| Field | Type | Description |
|------------|------|------|
| `dtqatr` | `ATR` | Data queue attribute (TA_TFIFO/TA_TPRI) |
| `dtqcnt` | `UINT` | Data queue capacity (number of data elements) |
| `dtq` | `VP` | Start address of data queue area |

### T_RDTQ - Data Queue State Reference Packet

Data queue state information returned by `ref_dtq`.

```c
typedef struct t_rdtq {
    ID      stskid;     /* Send-waiting task ID (head of wait queue) */
    ID      rtskid;     /* Receive-waiting task ID (head of wait queue) */
    UINT    sdtqcnt;    /* Number of data elements in the data queue */
} T_RDTQ;
```

| Field | Type | Description |
|------------|------|------|
| `stskid` | `ID` | Task ID at the head of the send wait queue |
| `rtskid` | `ID` | Task ID at the head of the receive wait queue |
| `sdtqcnt` | `UINT` | Number of data elements in the queue |

## Mailboxes

### T_CMBX - Mailbox Creation Information Packet

Mailbox creation information passed to `cre_mbx` / `acre_mbx`.

```c
typedef struct t_cmbx {
    ATR     mbxatr;     /* Mailbox attribute */
    PRI     maxmpri;    /* Maximum message priority */
    VP      mprihd;     /* Start address of message queue */
} T_CMBX;
```

| Field | Type | Description |
|------------|------|------|
| `mbxatr` | `ATR` | Mailbox attribute (TA_TFIFO/TA_TPRI, TA_MFIFO/TA_MPRI) |
| `maxmpri` | `PRI` | Maximum message priority |
| `mprihd` | `VP` | Start address of message queue |

### T_RMBX - Mailbox State Reference Packet

Mailbox state information returned by `ref_mbx`.

```c
typedef struct t_rmbx {
    ID      wtskid;     /* Waiting task ID (head of wait queue) */
    T_MSG*  pk_msg;     /* Start address of message packet */
} T_RMBX;
```

| Field | Type | Description |
|------------|------|------|
| `wtskid` | `ID` | Task ID at the head of the wait queue |
| `pk_msg` | `T_MSG*` | Message packet at the head of the message queue |

## Mutexes

### T_CMTX - Mutex Creation Information Packet

Mutex creation information passed to `cre_mtx` / `acre_mtx`.

```c
typedef struct t_cmtx {
    ATR     mtxatr;     /* Mutex attribute */
    PRI     ceilpri;    /* Mutex ceiling priority */
} T_CMTX;
```

| Field | Type | Description |
|------------|------|------|
| `mtxatr` | `ATR` | Mutex attribute (TA_INHERIT/TA_CEILING) |
| `ceilpri` | `PRI` | Ceiling priority (when TA_CEILING is used) |

### T_RMTX - Mutex State Reference Packet

Mutex state information returned by `ref_mtx`.

```c
typedef struct t_rmtx {
    ID      htskid;     /* Lock-holding task ID */
    ID      wtskid;     /* Waiting task ID (head of wait queue) */
} T_RMTX;
```

| Field | Type | Description |
|------------|------|------|
| `htskid` | `ID` | ID of the task locking the mutex |
| `wtskid` | `ID` | Task ID at the head of the wait queue |

## Message Buffers

### T_CMBF - Message Buffer Creation Information Packet

Message buffer creation information passed to `cre_mbf` / `acre_mbf`.

```c
typedef struct t_cmbf {
    ATR     mbfatr;     /* Message buffer attribute */
    UINT    maxmsz;     /* Maximum message size */
    SIZE    mbfsz;      /* Message buffer size (bytes) */
    VP      mbf;        /* Start address of message buffer area */
} T_CMBF;
```

| Field | Type | Description |
|------------|------|------|
| `mbfatr` | `ATR` | Message buffer attribute |
| `maxmsz` | `UINT` | Maximum message size |
| `mbfsz` | `SIZE` | Total buffer size (bytes) |
| `mbf` | `VP` | Start address of buffer area |

### T_RMBF - Message Buffer State Reference Packet

Message buffer state information returned by `ref_mbf`.

```c
typedef struct t_rmbf {
    ID      stskid;     /* Send-waiting task ID (head of wait queue) */
    ID      rtskid;     /* Receive-waiting task ID (head of wait queue) */
    UINT    smsgcnt;    /* Number of messages in the buffer */
    SIZE    fmbfsz;     /* Free area size */
} T_RMBF;
```

| Field | Type | Description |
|------------|------|------|
| `stskid` | `ID` | Task ID at the head of the send wait queue |
| `rtskid` | `ID` | Task ID at the head of the receive wait queue |
| `smsgcnt` | `UINT` | Number of messages in the buffer |
| `fmbfsz` | `SIZE` | Free area size (bytes) |

## Rendezvous Ports

### T_CPOR - Rendezvous Port Creation Information Packet

Rendezvous port creation information passed to `cre_por` / `acre_por`.

```c
typedef struct t_cpor {
    ATR     poratr;     /* Rendezvous port attribute */
    UINT    maxcmsz;    /* Maximum call message size */
    UINT    maxrmsz;    /* Maximum reply message size */
} T_CPOR;
```

| Field | Type | Description |
|------------|------|------|
| `poratr` | `ATR` | Rendezvous port attribute |
| `maxcmsz` | `UINT` | Maximum call message size |
| `maxrmsz` | `UINT` | Maximum reply message size |

### T_RPOR - Rendezvous Port State Reference Packet

Rendezvous port state information returned by `ref_por`.

```c
typedef struct t_rpor {
    ID      ctskid;     /* Call-waiting task ID (head of wait queue) */
    ID      atskid;     /* Accept-waiting task ID (head of wait queue) */
} T_RPOR;
```

| Field | Type | Description |
|------------|------|------|
| `ctskid` | `ID` | Task ID at the head of the call wait queue |
| `atskid` | `ID` | Task ID at the head of the accept wait queue |

### T_RRDV - Rendezvous State Reference Packet

Rendezvous state information returned by `ref_rdv`.

```c
typedef struct t_rrdv {
    ID      wtskid;     /* ID of task waiting for rendezvous completion */
} T_RRDV;
```

| Field | Type | Description |
|------------|------|------|
| `wtskid` | `ID` | ID of the task waiting for rendezvous completion |

## Fixed-Size Memory Pools

### T_CMPF - Fixed-Size Memory Pool Creation Information Packet

Fixed-size memory pool creation information passed to `cre_mpf` / `acre_mpf`.

```c
typedef struct t_cmpf {
    ATR     mpfatr;     /* Fixed-size memory pool attribute */
    UINT    blkcnt;     /* Number of memory blocks */
    UINT    blksz;      /* Memory block size */
    VP      mpf;        /* Start address of memory pool area */
} T_CMPF;
```

| Field | Type | Description |
|------------|------|------|
| `mpfatr` | `ATR` | Fixed-size memory pool attribute |
| `blkcnt` | `UINT` | Number of memory blocks |
| `blksz` | `UINT` | Size of each memory block (bytes) |
| `mpf` | `VP` | Start address of memory pool area |

### T_RMPF - Fixed-Size Memory Pool State Reference Packet

Fixed-size memory pool state information returned by `ref_mpf`.

```c
typedef struct t_rmpf {
    ID      wtskid;     /* Waiting task ID (head of wait queue) */
    UINT    fblkcnt;    /* Number of free memory blocks */
} T_RMPF;
```

| Field | Type | Description |
|------------|------|------|
| `wtskid` | `ID` | Task ID at the head of the wait queue |
| `fblkcnt` | `UINT` | Number of free memory blocks |

## Variable-Size Memory Pools

### T_CMPL - Variable-Size Memory Pool Creation Information Packet

Variable-size memory pool creation information passed to `cre_mpl` / `acre_mpl`.

```c
typedef struct t_cmpl {
    ATR     mplatr;     /* Variable-size memory pool attribute */
    SIZE    mplsz;      /* Memory pool size */
    VP      mpl;        /* Start address of memory pool area */
} T_CMPL;
```

| Field | Type | Description |
|------------|------|------|
| `mplatr` | `ATR` | Variable-size memory pool attribute |
| `mplsz` | `SIZE` | Memory pool size (bytes) |
| `mpl` | `VP` | Start address of memory pool area |

### T_RMPL - Variable-Size Memory Pool State Reference Packet

Variable-size memory pool state information returned by `ref_mpl`.

```c
typedef struct t_rmpl {
    ID      wtskid;     /* Waiting task ID (head of wait queue) */
    SIZE    fmplsz;     /* Total size of free area */
    UINT    fblksz;     /* Maximum block size currently obtainable */
} T_RMPL;
```

| Field | Type | Description |
|------------|------|------|
| `wtskid` | `ID` | Task ID at the head of the wait queue |
| `fmplsz` | `SIZE` | Total size of the free area (bytes) |
| `fblksz` | `UINT` | Maximum block size currently obtainable |

## Cyclic Handlers

### T_CCYC - Cyclic Handler Creation Information Packet

Cyclic handler creation information passed to `cre_cyc` / `acre_cyc`.

```c
typedef struct t_ccyc {
    ATR     cycatr;     /* Cyclic handler attribute */
    VP_INT  exinf;      /* Cyclic handler extended information */
    FP      cychdr;     /* Cyclic handler start address */
    RELTIM  cyctim;     /* Cyclic handler activation cycle */
    RELTIM  cycphs;     /* Cyclic handler activation phase */
} T_CCYC;
```

| Field | Type | Description |
|------------|------|------|
| `cycatr` | `ATR` | Cyclic handler attribute (TA_STA, TA_PHS) |
| `exinf` | `VP_INT` | Extended information |
| `cychdr` | `FP` | Cyclic handler function address |
| `cyctim` | `RELTIM` | Activation cycle |
| `cycphs` | `RELTIM` | Activation phase |

### T_RCYC - Cyclic Handler State Reference Packet

Cyclic handler state information returned by `ref_cyc`.

```c
typedef struct t_rcyc {
    STAT    cycstat;    /* Cyclic handler state */
    RELTIM  lefttim;    /* Remaining time until next activation */
} T_RCYC;
```

| Field | Type | Description |
|------------|------|------|
| `cycstat` | `STAT` | Cyclic handler state (TCYC_STP/TCYC_STA) |
| `lefttim` | `RELTIM` | Remaining time until next activation |

## Alarm Handlers

### T_CALM - Alarm Handler Creation Information Packet

Alarm handler creation information passed to `cre_alm` / `acre_alm`.

```c
typedef struct t_calm {
    ATR     almatr;     /* Alarm handler attribute */
    VP_INT  exinf;      /* Alarm handler extended information */
    FP      almhdr;     /* Alarm handler start address */
} T_CALM;
```

| Field | Type | Description |
|------------|------|------|
| `almatr` | `ATR` | Alarm handler attribute |
| `exinf` | `VP_INT` | Extended information |
| `almhdr` | `FP` | Alarm handler function address |

### T_RALM - Alarm Handler State Reference Packet

Alarm handler state information returned by `ref_alm`.

```c
typedef struct t_ralm {
    STAT    almstat;    /* Alarm handler state */
    RELTIM  lefttim;    /* Remaining time until activation */
} T_RALM;
```

| Field | Type | Description |
|------------|------|------|
| `almstat` | `STAT` | Alarm handler state (TALM_STP/TALM_STA) |
| `lefttim` | `RELTIM` | Remaining time until activation |

## Overrun Handlers

### T_DOVR - Overrun Handler Definition Packet

Overrun handler definition information passed to `def_ovr`.

```c
typedef struct t_dovr {
    ATR     ovratr;     /* Overrun handler attribute */
    FP      ovrhdr;     /* Overrun handler start address */
} T_DOVR;
```

| Field | Type | Description |
|------------|------|------|
| `ovratr` | `ATR` | Overrun handler attribute |
| `ovrhdr` | `FP` | Overrun handler function address |

### T_ROVR - Overrun Handler State Reference Packet

Overrun handler state information returned by `ref_ovr`.

```c
typedef struct t_rovr {
    STAT    ovrstat;    /* Overrun handler state */
    OVRTIM  leftotm;    /* Remaining processor time */
} T_ROVR;
```

| Field | Type | Description |
|------------|------|------|
| `ovrstat` | `STAT` | Overrun handler state (TOVR_STP/TOVR_STA) |
| `leftotm` | `OVRTIM` | Remaining processor time |

## System Management

### T_RSYS - System State Reference Packet

System state information returned by `ref_sys`.

```c
typedef struct t_rsys {
} T_RSYS;
```

An empty structure. Unused in this implementation.

### T_RCFG - Configuration Information Reference Packet

Configuration information returned by `ref_cfg`.

```c
typedef struct t_rcfg {
} T_RCFG;
```

An empty structure. Unused in this implementation.

### T_RVER - Version Information Reference Packet

Version information returned by `ref_ver`.

```c
typedef struct t_rver {
    UH      maker;      /* Kernel maker code */
    UH      prid;       /* Kernel ID */
    UH      spver;      /* ITRON version number */
    UH      prver;      /* Kernel version number */
    UH      prno[4];    /* Kernel product management information */
} T_RVER;
```

| Field | Type | Description |
|------------|------|------|
| `maker` | `UH` | Maker code (TKERNEL_MAKER=0x0000) |
| `prid` | `UH` | Kernel ID (TKERNEL_PRID=0x0001) |
| `spver` | `UH` | ITRON specification version (TKERNEL_SPVER=0x5400 = v4.0.0) |
| `prver` | `UH` | Kernel version (TKERNEL_PRVER=0x0000) |
| `prno` | `UH[4]` | Product management information (4 elements) |

## Interrupt Management

### T_DINH - Interrupt Handler Definition Packet

Interrupt handler definition information passed to `def_inh`.

```c
typedef struct t_dinh {
    ATR     inhatr;     /* Interrupt handler attribute */
    FP      inthdr;     /* Interrupt handler start address */
} T_DINH;
```

| Field | Type | Description |
|------------|------|------|
| `inhatr` | `ATR` | Interrupt handler attribute |
| `inthdr` | `FP` | Interrupt handler function address |

### T_CISR - Interrupt Service Routine Creation Information Packet

Interrupt service routine creation information passed to `cre_isr` / `acre_isr`.

```c
typedef struct t_cisr {
    ATR     isratr;     /* Interrupt service routine attribute */
    VP_INT  exinf;      /* Extended information */
    INTNO   intno;      /* Interrupt number */
    FP      isr;        /* Interrupt service routine start address */
} T_CISR;
```

| Field | Type | Description |
|------------|------|------|
| `isratr` | `ATR` | Interrupt service routine attribute |
| `exinf` | `VP_INT` | Extended information |
| `intno` | `INTNO` | Target interrupt number |
| `isr` | `FP` | Interrupt service routine function address |

### T_RISR - Interrupt Service Routine State Reference Packet

Interrupt service routine state information returned by `ref_isr`.

```c
typedef struct t_risr {
} T_RISR;
```

An empty structure. Unused in this implementation.

## Extended Service Calls and CPU Exceptions

### T_DSVC - Extended Service Call Definition Packet

Extended service call definition information passed to `def_svc`.

```c
typedef struct t_dsvc {
    ATR     svcatr;     /* Extended service call attribute */
    FP      svcrtn;     /* Extended service call start address */
} T_DSVC;
```

| Field | Type | Description |
|------------|------|------|
| `svcatr` | `ATR` | Extended service call attribute |
| `svcrtn` | `FP` | Extended service call function address |

### T_DEXC - CPU Exception Handler Definition Packet

CPU exception handler definition information passed to `def_exc`.

```c
typedef struct t_dexc {
    ATR     excatr;     /* CPU exception handler attribute */
    FP      exchdr;     /* CPU exception handler start address */
} T_DEXC;
```

| Field | Type | Description |
|------------|------|------|
| `excatr` | `ATR` | CPU exception handler attribute |
| `exchdr` | `FP` | CPU exception handler function address |

## Byte-Order Conversion Macros (i386)

Because i386 is little-endian, conversion to and from network byte order (big-endian) is required.

| Macro | Description |
|--------|------|
| `htons(x)` | Host → network (16 bits) |
| `htonl(x)` | Host → network (32 bits) |
| `ntohs(x)` | Network → host (16 bits). Identical to `htons` |
| `ntohl(x)` | Network → host (32 bits). Identical to `htonl` |

```c
#define htons(x)  ((((x << 8) & 0xff00) | ((x >> 8) & 0x00ff)) & 0xffff)
#define htonl(x)  (((x << 8) & 0x00ff0000) | \
                   ((x << 24) & 0xff000000) | \
                   ((x >> 8) & 0x0000ff00) | \
                   ((x >> 24) & 0x000000ff))
#define ntohs(x)  htons(x)
#define ntohl(x)  htonl(x)
```

Since little-endian <-> big-endian conversion is a symmetric operation, `ntohs` / `ntohl` are defined as aliases of `htons` / `htonl`, respectively.
