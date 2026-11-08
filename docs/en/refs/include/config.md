# include/config.h - Kernel Configuration Constants

## Overview

A header file that defines the configuration constants of the tiny-itron kernel.
It specifies the priority ranges, kernel identification information, queuing limits, bit pattern widths, timer tick, and the maximum IDs of the various objects.

## Priority Ranges

### Task Priority

| Constant | Value | Description |
|------|-----|------|
| `TMIN_TPRI` | `1` | Minimum task priority (highest priority) |
| `TMAX_TPRI` | `16` | Maximum task priority (lowest priority) |

The smaller the number, the higher the priority. In this kernel, 1 (highest) through 16 (lowest) can be used.

### Message Priority

| Constant | Value | Description |
|------|-----|------|
| `TMIN_MPRI` | `1` | Minimum message priority |
| `TMAX_MPRI` | `16` | Maximum message priority |

Used as the message priority when a mailbox's `TA_MPRI` attribute is in use.

## Kernel Identification Information

| Constant | Value | Description |
|------|--------|------|
| `TKERNEL_MAKER` | `0x0000` | Maker code (experimental system) |
| `TKERNEL_PRID` | `0x0001` | Kernel product ID |
| `TKERNEL_SPVER` | `0x5400` | ITRON specification version (v4.0.0) |
| `TKERNEL_PRVER` | `0x0000` | Kernel version (0.0.0) |

The value `0x5400` of `TKERNEL_SPVER` indicates Micro ITRON specification version 4.0.0.
The upper byte `0x54` represents the specification code, and the lower byte `0x00` represents the minor version.

These values are returned through the `T_RVER` structure by the `ref_ver` service call.

## Queuing and Nesting Limits

| Constant | Value | Description |
|------|-----|------|
| `TMAX_ACTCNT` | `16` | Maximum queuing count for task activation requests |
| `TMAX_WUPCNT` | `16` | Maximum queuing count for task wakeup requests |
| `TMAX_SUSCNT` | `16` | Maximum nesting count for forced task suspension |

These limit, respectively, the number of activation requests that can be queued by consecutive `act_tsk` calls, the number of `wup_tsk` wakeup requests, and the nesting count of `sus_tsk`. Exceeding the limit returns `E_QOVR`.

## Bit Pattern Widths

| Constant | Value | Description |
|------|-----|------|
| `TBIT_TEXPTN` | `32` | Task exception factor bit pattern width |
| `TBIT_FLGPTN` | `32` | Event flag bit pattern width |
| `TBIT_RDVPTN` | `32` | Rendezvous bit pattern width |

All are 32 bits. This corresponds to i386's `UINT` (32 bits).

## Timer Tick

| Constant | Value | Description |
|------|------|------|
| `TIC_NUME` | `17` | Timer tick numerator (~17 milliseconds) |
| `TIC_DENO` | `1000` | Timer tick denominator |

Timer tick = `TIC_NUME / TIC_DENO` = 17/1000 seconds ≈ 17 milliseconds.
Because the PIT is set to HZ=60 (counter = 1193182/60 = 19886), the actual period is
1193182/19886 ≈ 16.7ms. `TIC_NUME=17` is the nearest integer value.

`isig_tim` is called on every timer interrupt and advances the system time by 17ms each time.

## Semaphore Limit

| Constant | Value | Description |
|------|-------|------|
| `TMAX_MAXSEM` | `65535` | Upper limit of the maximum semaphore resource count |

The maximum value that can be specified for `T_CSEM.maxsem`.

## Maximum Object IDs

Custom constants outside the ITRON specification. They specify the maximum number of IDs for each kind of kernel object.
Since IDs start at 1, the usable IDs are 1 through MAX_xxxID.

### Main Objects

| Constant | Value | Description |
|------|-----|------|
| `MAX_TSKID` | `16` | Maximum task ID |
| `MAX_SEMID` | `16` | Maximum semaphore ID |
| `MAX_FLGID` | `16` | Maximum event flag ID |
| `MAX_DTQID` | `16` | Maximum data queue ID |
| `MAX_MBXID` | `16` | Maximum mailbox ID |
| `MAX_MTXID` | `16` | Maximum mutex ID |

### Memory Management

| Constant | Value | Description |
|------|-----|------|
| `MAX_MPFID` | `16` | Maximum fixed-size memory pool ID |
| `MAX_MPLID` | `16` | Maximum variable-size memory pool ID |

### Messages and Rendezvous

| Constant | Value | Description |
|------|-----|------|
| `MAX_MBFID` | `16` | Maximum message buffer ID |
| `MAX_PORID` | `16` | Maximum rendezvous port ID |

### Time Management

| Constant | Value | Description |
|------|-----|------|
| `MAX_CYCID` | `16` | Maximum cyclic handler ID |
| `MAX_ALMID` | `16` | Maximum alarm handler ID |

### Interrupts and System

| Constant | Value | Description |
|------|-----|------|
| `MAX_INHID` | `16` | Maximum interrupt handler ID |
| `MAX_EXCID` | `16` | Maximum CPU exception handler ID |
| `MAX_SVCID` | `16` | Maximum extended service call ID |
| `MAX_ISRID` | `15` | Maximum interrupt service routine ID (0-15) |
| `MAX_FNCD` | `16` | Maximum number of function codes |
| `MAX_EXC` | `15` | Maximum number of CPU exceptions (0-15) |

Since `MAX_ISRID` and `MAX_EXC` start at 0, the 16 values 0-15 are usable.
