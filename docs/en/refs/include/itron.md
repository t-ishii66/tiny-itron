# include/itron.h - ITRON API Type Definitions and Function Codes

## Overview

A header file that defines the type definitions, error codes, attribute constants, and function codes of the Micro ITRON v4.0.0 specification.
It is the core header of the ITRON API, referenced by both the kernel and user tasks.

At the end it does `#include` of `types.h`, so the structure definitions are also pulled in indirectly.

## Basic Data Types

### Primitive Types

| Type name | C definition | Description |
|------|--------|------|
| `B` | `char` | Signed 8-bit |
| `UB` | `unsigned char` | Unsigned 8-bit |
| `H` | `short` | Signed 16-bit |
| `UH` | `unsigned short` | Unsigned 16-bit |
| `W` | `long` | Signed 32-bit |
| `UW` | `unsigned long` | Unsigned 32-bit |

### Pointers to Unknown Types

| Type name | C definition | Description |
|------|--------|------|
| `VB` | `unsigned char*` | Pointer to unknown 8-bit type |
| `VH` | `unsigned short*` | Pointer to unknown 16-bit type |
| `VW` | `unsigned long*` | Pointer to unknown 32-bit type |
| `VP` | `char*` | Generic pointer (normally `void*`, but `char*` in this implementation) |

### Function and Natural Integer Types

| Type name | C definition | Description |
|------|--------|------|
| `FP` | `void(*)()` | Function pointer (task start address, etc.) |
| `INT` | `int` | Natural integer |
| `UINT` | `unsigned int` | Natural unsigned integer |

### ITRON Standard Types

| Type name | C definition | Description |
|------|--------|------|
| `BOOL` | `INT` | Boolean value (TRUE=1, FALSE=0) |
| `FN` | `INT` | Function code |
| `ER` | `INT` | Error code |
| `ID` | `INT` | Object ID number |
| `ATR` | `UINT` | Object attribute |
| `STAT` | `UINT` | Object state |
| `MODE` | `UINT` | Service call mode |
| `PRI` | `INT` | Priority |
| `SIZE` | `UINT` | Memory area size |
| `TMO` | `UINT` | Timeout |
| `RELTIM` | `UINT` | Relative time |
| `VP_INT` | `INT` | Pointer or integer |

### Error-or-Return-Value Types

| Type name | C definition | Description |
|------|--------|------|
| `ER_BOOL` | `INT` | Error code or boolean value |
| `ER_ID` | `INT` | Error code or ID number |
| `ER_UINT` | `UINT` | Error code or unsigned integer |

### System Time

| Type name | C definition | Description |
|------|--------|------|
| `SYSTIM` | `struct { W l; W h; }` | System time (lower l, upper h) |

### Bit Patterns and Others

| Type name | C definition | Description |
|------|--------|------|
| `TEXPTN` | `UINT` | Task exception factor bit pattern |
| `FLGPTN` | `UINT` | Event flag bit pattern |
| `T_MSG` | `UINT` | Message header (simplified implementation) |
| `RDVPTN` | `UINT` | Rendezvous bit pattern |
| `RDVNO` | `UINT` | Rendezvous number |
| `OVRTIM` | `UINT` | Processor time |
| `INHNO` | `UINT` | Interrupt handler number |
| `INTNO` | `UINT` | Interrupt number |
| `EXCNO` | `UINT` | CPU exception number |

### Message with Priority

```c
typedef struct t_msg_pri {
    T_MSG   msgque;     /* Message queue */
    PRI     msgpri;     /* Message priority */
} T_MSG_PRI;
```

## General Constants

| Constant | Value | Description |
|------|-----|------|
| `NULL` | `0` | Null pointer |
| `TRUE` | `1` | True |
| `FALSE` | `0` | False |

## Error Codes

| Constant | Value | Description |
|------|-----|------|
| `E_OK` | `0` | Normal completion |
| `E_SYS` | `-5` | System error |
| `E_NOSPT` | `-9` | Unsupported function |
| `E_RSFN` | `-10` | Reserved function code |
| `E_RSATR` | `-11` | Reserved attribute |
| `E_PAR` | `-17` | Parameter error |
| `E_ID` | `-18` | Invalid ID number |
| `E_CTX` | `-25` | Context error |
| `E_MACV` | `-26` | Memory access violation |
| `E_OACV` | `-27` | Object access violation |
| `E_ILUSE` | `-28` | Illegal service call use |
| `E_NOMEM` | `-33` | Insufficient memory |
| `E_NOID` | `-34` | No ID number available |
| `E_OBJ` | `-41` | Object state error |
| `E_NOEXS` | `-42` | Non-existent object |
| `E_QOVR` | `-43` | Queuing overflow |
| `E_RLWAI` | `-49` | Forced release from waiting |
| `E_TMOUT` | `-50` | Polling failure or timeout |
| `E_DLT` | `-51` | Waiting object deleted |
| `E_CLS` | `-52` | Waiting object state changed |
| `E_WBLK` | `-57` | Non-blocking call accepted |
| `E_BOVR` | `-58` | Buffer overflow |

### Error Code Macros

| Macro | Definition | Description |
|--------|------|------|
| `MERCD(x)` | `(x & 0xff)` | Extract main error code |
| `SERCD(x)` | `((x >> 8) & 0xff)` | Extract sub error code |

## Attribute and Mode Constants

### Common Attributes

| Constant | Value | Description |
|------|-----|------|
| `TA_NULL` | `0x00` | No attribute specified |
| `TA_HLNG` | `0x00` | High-level language interface |
| `TA_ASM` | `0x01` | Assembly language interface |

### Task Wait Queue Attributes

| Constant | Value | Description |
|------|-----|------|
| `TA_TFIFO` | `0x00` | Task wait queue in FIFO order |
| `TA_TPRI` | `0x01` | Task wait queue in priority order |

### Message Queue Attributes

| Constant | Value | Description |
|------|-----|------|
| `TA_MFIFO` | `0x00` | Message queue in FIFO order |
| `TA_MPRI` | `0x02` | Message queue in priority order |

### Task Attributes

| Constant | Value | Description |
|------|-----|------|
| `TA_ACT` | `0x02` | Activate on creation |
| `TA_RSTR` | `0x04` | Restricted task |

### Event Flag Attributes

| Constant | Value | Description |
|------|-----|------|
| `TA_WSGL` | `0x00` | Single task waiting |
| `TA_WMUL` | `0x02` | Multiple tasks waiting |
| `TA_CLR` | `0x04` | Clear when condition is satisfied |

### Mutex Attributes

| Constant | Value | Description |
|------|-----|------|
| `TA_INHERIT` | `0x02` | Priority inheritance protocol |
| `TA_CEILING` | `0x03` | Priority ceiling protocol |

### Cyclic Handler Attributes

| Constant | Value | Description |
|------|-----|------|
| `TA_STA` | `0x02` | Start operation on creation |
| `TA_PHS` | `0x04` | Preserve phase |

### Event Flag Wait Modes

| Constant | Value | Description |
|------|-----|------|
| `TWF_ANDW` | `0x00` | AND wait (all bits match) |
| `TWF_ORW` | `0x01` | OR wait (any bit matches) |

### Timeout

| Constant | Value | Description |
|------|-----|------|
| `TMO_POL` | `0` | Polling (return immediately) |
| `TMO_FEVR` | `-1` | Wait forever |
| `TMO_NBLK` | `-2` | Non-blocking |

## Task States

| Constant | Value | Description |
|------|------|------|
| `TTS_RUN` | `0x01` | Running state |
| `TTS_RDY` | `0x02` | Ready state |
| `TTS_WAI` | `0x04` | Waiting state |
| `TTS_SUS` | `0x08` | Suspended state |
| `TTS_WAS` | `0x0c` | Waiting-suspended state (WAI + SUS) |
| `TTS_DMT` | `0x10` | Dormant state |
| `TTS_NON` | `0x00` | Non-existent state |

## Wait Factors

| Constant | Value | Description |
|------|--------|------|
| `TTW_SLP` | `0x0001` | Waiting for wakeup |
| `TTW_DLY` | `0x0002` | Waiting for time to elapse |
| `TTW_SEM` | `0x0004` | Waiting for semaphore resource |
| `TTW_FLG` | `0x0008` | Waiting for event flag |
| `TTW_SDTQ` | `0x0010` | Waiting to send to data queue |
| `TTW_RDTQ` | `0x0020` | Waiting to receive from data queue |
| `TTW_MBX` | `0x0040` | Waiting to receive from mailbox |
| `TTW_MTX` | `0x0080` | Waiting to lock mutex |
| `TTW_SMBF` | `0x0100` | Waiting to send to message buffer |
| `TTW_RMBF` | `0x0200` | Waiting to receive from message buffer |
| `TTW_CAL` | `0x0400` | Waiting for rendezvous call |
| `TTW_ACP` | `0x0800` | Waiting for rendezvous acceptance |
| `TTW_RDV` | `0x1000` | Waiting for rendezvous completion |
| `TTW_MPF` | `0x2000` | Waiting to get fixed-size memory block |
| `TTW_MPL` | `0x4000` | Waiting to get variable-size memory block |

## Other State Constants

### Task Exception Handling

| Constant | Value | Description |
|------|-----|------|
| `TTEX_ENA` | `0x00` | Task exception handling enabled |
| `TTEX_DIS` | `0x01` | Task exception handling disabled |

### Cyclic Handler State

| Constant | Value | Description |
|------|-----|------|
| `TCYC_STP` | `0x00` | Cyclic handler stopped |
| `TCYC_STA` | `0x01` | Cyclic handler operating |

### Alarm Handler State

| Constant | Value | Description |
|------|-----|------|
| `TALM_STP` | `0x00` | Alarm handler stopped |
| `TALM_STA` | `0x01` | Alarm handler operating |

### Overrun Handler State

| Constant | Value | Description |
|------|-----|------|
| `TOVR_STP` | `0x00` | Overrun handler stopped |
| `TOVR_STA` | `0x01` | Overrun handler operating |

### Task Self-Reference Constants

| Constant | Value | Description |
|------|-----|------|
| `TSK_SELF` | `0` | Specifies the invoking task |
| `TSK_NONE` | `0` | No task specified |
| `TPRI_SELF` | `0` | Priority of the invoking task |
| `TPRI_INI` | `0` | Initial priority |

## Function Codes

Function codes used for syscall dispatch. All are defined as negative values.

### Task Management

| Constant | Value | Description |
|------|------|------|
| `TFN_CRE_TSK` | `-0x05` | Create task |
| `TFN_DEL_TSK` | `-0x06` | Delete task |
| `TFN_ACT_TSK` | `-0x07` | Activate task |
| `TFN_CAN_ACT` | `-0x08` | Cancel task activation requests |
| `TFN_STA_TSK` | `-0x09` | Activate task (with start code) |
| `TFN_EXT_TSK` | `-0x0a` | Terminate invoking task |
| `TFN_EXD_TSK` | `-0x0b` | Terminate and delete invoking task |
| `TFN_TER_TSK` | `-0x0c` | Forcibly terminate task |
| `TFN_CHG_PRI` | `-0x0d` | Change task priority |
| `TFN_GET_PRI` | `-0x0e` | Reference task priority |
| `TFN_REF_TSK` | `-0x0f` | Reference task state |
| `TFN_REF_TST` | `-0x10` | Reference task state (simplified) |

### Wakeup and Waiting

| Constant | Value | Description |
|------|------|------|
| `TFN_SLP_TSK` | `-0x11` | Wait for wakeup |
| `TFN_TSLP_TSK` | `-0x12` | Wait for wakeup (with timeout) |
| `TFN_WUP_TSK` | `-0x13` | Wake up task |
| `TFN_CAN_WUP` | `-0x14` | Cancel task wakeup requests |
| `TFN_REL_WAI` | `-0x15` | Forcibly release from waiting |
| `TFN_SUS_TSK` | `-0x16` | Suspend task |
| `TFN_RSM_TSK` | `-0x17` | Resume suspended task |
| `TFN_FRSM_TSK` | `-0x18` | Forcibly resume suspended task |
| `TFN_DLY_TSK` | `-0x19` | Delay task |

### Task Exception Handling

| Constant | Value | Description |
|------|------|------|
| `TFN_DEF_TEX` | `-0x1b` | Define task exception handling routine |
| `TFN_RAS_TEX` | `-0x1c` | Request task exception handling |
| `TFN_DIS_TEX` | `-0x1d` | Disable task exception handling |
| `TFN_ENA_TEX` | `-0x1e` | Enable task exception handling |
| `TFN_SNS_TEX` | `-0x1f` | Reference task exception handling state |
| `TFN_REF_TEX` | `-0x20` | Reference task exception handling state (detailed) |

### Semaphores

| Constant | Value | Description |
|------|------|------|
| `TFN_CRE_SEM` | `-0x21` | Create semaphore |
| `TFN_DEL_SEM` | `-0x22` | Delete semaphore |
| `TFN_SIG_SEM` | `-0x23` | Release semaphore resource |
| `TFN_WAI_SEM` | `-0x25` | Acquire semaphore resource (waiting) |
| `TFN_POL_SEM` | `-0x26` | Acquire semaphore resource (polling) |
| `TFN_TWAI_SEM` | `-0x27` | Acquire semaphore resource (with timeout) |
| `TFN_REF_SEM` | `-0x28` | Reference semaphore state |

### Event Flags

| Constant | Value | Description |
|------|------|------|
| `TFN_CRE_FLG` | `-0x29` | Create event flag |
| `TFN_DEL_FLG` | `-0x2a` | Delete event flag |
| `TFN_SET_FLG` | `-0x2b` | Set event flag |
| `TFN_CLR_FLG` | `-0x2c` | Clear event flag |
| `TFN_WAI_FLG` | `-0x2d` | Wait for event flag |
| `TFN_POL_FLG` | `-0x2e` | Wait for event flag (polling) |
| `TFN_TWAI_FLG` | `-0x2f` | Wait for event flag (with timeout) |
| `TFN_REF_FLG` | `-0x30` | Reference event flag state |

### Data Queues

| Constant | Value | Description |
|------|------|------|
| `TFN_CRE_DTQ` | `-0x31` | Create data queue |
| `TFN_DEL_DTQ` | `-0x32` | Delete data queue |
| `TFN_SND_DTQ` | `-0x35` | Send to data queue (waiting) |
| `TFN_PSND_DTQ` | `-0x36` | Send to data queue (polling) |
| `TFN_TSND_DTQ` | `-0x37` | Send to data queue (with timeout) |
| `TFN_FSND_DTQ` | `-0x38` | Forcibly send to data queue |
| `TFN_RCV_DTQ` | `-0x39` | Receive from data queue (waiting) |
| `TFN_PRCV_DTQ` | `-0x3a` | Receive from data queue (polling) |
| `TFN_TRCV_DTQ` | `-0x3b` | Receive from data queue (with timeout) |
| `TFN_REF_DTQ` | `-0x3c` | Reference data queue state |

### Mailboxes

| Constant | Value | Description |
|------|------|------|
| `TFN_CRE_MBX` | `-0x3d` | Create mailbox |
| `TFN_DEL_MBX` | `-0x3e` | Delete mailbox |
| `TFN_SND_MBX` | `-0x3f` | Send to mailbox |
| `TFN_RCV_MBX` | `-0x41` | Receive from mailbox (waiting) |
| `TFN_PRCV_MBX` | `-0x42` | Receive from mailbox (polling) |
| `TFN_TRCV_MBX` | `-0x43` | Receive from mailbox (with timeout) |
| `TFN_REF_MBX` | `-0x44` | Reference mailbox state |

### Fixed-Size Memory Pools

| Constant | Value | Description |
|------|------|------|
| `TFN_CRE_MPF` | `-0x45` | Create fixed-size memory pool |
| `TFN_DEL_MPF` | `-0x46` | Delete fixed-size memory pool |
| `TFN_REL_MPF` | `-0x47` | Release fixed-size memory block |
| `TFN_GET_MPF` | `-0x49` | Get fixed-size memory block (waiting) |
| `TFN_PGET_MPF` | `-0x4a` | Get fixed-size memory block (polling) |
| `TFN_TGET_MPF` | `-0x4b` | Get fixed-size memory block (with timeout) |
| `TFN_REF_MPF` | `-0x4c` | Reference fixed-size memory pool state |

### Time Management

| Constant | Value | Description |
|------|------|------|
| `TFN_SET_TIM` | `-0x4d` | Set system time |
| `TFN_GET_TIM` | `-0x4e` | Reference system time |

### Cyclic Handlers

| Constant | Value | Description |
|------|------|------|
| `TFN_CRE_CYC` | `-0x4f` | Create cyclic handler |
| `TFN_DEL_CYC` | `-0x50` | Delete cyclic handler |
| `TFN_STA_CYC` | `-0x51` | Start cyclic handler operation |
| `TFN_STP_CYC` | `-0x52` | Stop cyclic handler operation |
| `TFN_REF_CYC` | `-0x53` | Reference cyclic handler state |

### Ready Queue and CPU Control

| Constant | Value | Description |
|------|------|------|
| `TFN_ROT_RDQ` | `-0x55` | Rotate ready queue |
| `TFN_GET_TID` | `-0x56` | Reference invoking task ID |
| `TFN_LOC_CPU` | `-0x59` | Lock CPU |
| `TFN_UNL_CPU` | `-0x5a` | Unlock CPU |
| `TFN_DIS_DSP` | `-0x5b` | Disable dispatching |
| `TFN_ENA_DSP` | `-0x5c` | Enable dispatching |
| `TFN_SNS_CTX` | `-0x5d` | Reference context |
| `TFN_SNS_LOC` | `-0x5e` | Reference CPU locked state |
| `TFN_SNS_DSP` | `-0x5f` | Reference dispatching disabled state |
| `TFN_SNS_DPN` | `-0x60` | Reference dispatch pending state |
| `TFN_REF_SYS` | `-0x61` | Reference system state |

### Interrupt Management

| Constant | Value | Description |
|------|------|------|
| `TFN_DEF_INH` | `-0x65` | Define interrupt handler |
| `TFN_CRE_ISR` | `-0x66` | Create interrupt service routine |
| `TFN_DEL_ISR` | `-0x67` | Delete interrupt service routine |
| `TFN_REF_ISR` | `-0x68` | Reference interrupt service routine state |
| `TFN_DIS_INT` | `-0x69` | Disable interrupt |
| `TFN_ENA_INT` | `-0x6a` | Enable interrupt |

### System Configuration and Extensions

| Constant | Value | Description |
|------|------|------|
| `TFN_DEF_SVC` | `-0x6d` | Define extended service call |
| `TFN_DEF_EXC` | `-0x6e` | Define CPU exception handler |
| `TFN_REF_CFG` | `-0x6f` | Reference configuration information |
| `TFN_REF_VER` | `-0x70` | Reference version information |

### For Interrupt Handlers (Those Starting with i)

| Constant | Value | Description |
|------|------|------|
| `TFN_IACT_TSK` | `-0x71` | Activate task (for interrupt handlers) |
| `TFN_IWUP_TSK` | `-0x72` | Wake up task (for interrupt handlers) |
| `TFN_IREL_WAI` | `-0x73` | Forcibly release from waiting (for interrupt handlers) |
| `TFN_IRAS_TEX` | `-0x74` | Request task exception handling (for interrupt handlers) |
| `TFN_ISIG_SEM` | `-0x75` | Release semaphore resource (for interrupt handlers) |
| `TFN_ISET_FLG` | `-0x76` | Set event flag (for interrupt handlers) |
| `TFN_IPSND_DTQ` | `-0x77` | Send to data queue (for interrupt handlers, polling) |
| `TFN_IFSND_DTQ` | `-0x78` | Forcibly send to data queue (for interrupt handlers) |
| `TFN_IROT_RDQ` | `-0x79` | Rotate ready queue (for interrupt handlers) |
| `TFN_IGET_TID` | `-0x7a` | Reference invoking task ID (for interrupt handlers) |
| `TFN_ILOC_CPU` | `-0x7b` | Lock CPU (for interrupt handlers) |
| `TFN_IUNL_CPU` | `-0x7c` | Unlock CPU (for interrupt handlers) |
| `TFN_ISIG_TIM` | `-0x7d` | Supply time tick (for interrupt handlers) |

### Mutexes

| Constant | Value | Description |
|------|------|------|
| `TFN_CRE_MTX` | `-0x81` | Create mutex |
| `TFN_DEL_MTX` | `-0x82` | Delete mutex |
| `TFN_UNL_MTX` | `-0x83` | Unlock mutex |
| `TFN_LOC_MTX` | `-0x85` | Lock mutex (waiting) |
| `TFN_PLOC_MTX` | `-0x86` | Lock mutex (polling) |
| `TFN_TLOC_MTX` | `-0x87` | Lock mutex (with timeout) |
| `TFN_REF_MTX` | `-0x88` | Reference mutex state |

### Message Buffers

| Constant | Value | Description |
|------|------|------|
| `TFN_CRE_MBF` | `-0x89` | Create message buffer |
| `TFN_DEL_MBF` | `-0x8a` | Delete message buffer |
| `TFN_SND_MBF` | `-0x8d` | Send to message buffer (waiting) |
| `TFN_PSND_MBF` | `-0x8e` | Send to message buffer (polling) |
| `TFN_TSND_MBF` | `-0x8f` | Send to message buffer (with timeout) |
| `TFN_RCV_MBF` | `-0x91` | Receive from message buffer (waiting) |
| `TFN_PRCV_MBF` | `-0x92` | Receive from message buffer (polling) |
| `TFN_TRCV_MBF` | `-0x93` | Receive from message buffer (with timeout) |
| `TFN_REF_MBF` | `-0x94` | Reference message buffer state |

### Rendezvous Ports

| Constant | Value | Description |
|------|------|------|
| `TFN_CRE_POR` | `-0x95` | Create rendezvous port |
| `TFN_DEL_POR` | `-0x96` | Delete rendezvous port |
| `TFN_CAL_POR` | `-0x97` | Call rendezvous |
| `TFN_TCAL_POR` | `-0x98` | Call rendezvous (with timeout) |
| `TFN_ACP_POR` | `-0x99` | Accept rendezvous |
| `TFN_PACP_POR` | `-0x9a` | Accept rendezvous (polling) |
| `TFN_TACP_POR` | `-0x9b` | Accept rendezvous (with timeout) |
| `TFN_FWD_POR` | `-0x9c` | Forward rendezvous |
| `TFN_RPL_RDV` | `-0x9d` | Reply to rendezvous |
| `TFN_REF_POR` | `-0x9e` | Reference rendezvous port state |
| `TFN_REF_RDV` | `-0x9f` | Reference rendezvous state |

### Variable-Size Memory Pools

| Constant | Value | Description |
|------|------|------|
| `TFN_CRE_MPL` | `-0xa1` | Create variable-size memory pool |
| `TFN_DEL_MPL` | `-0xa2` | Delete variable-size memory pool |
| `TFN_REL_MPL` | `-0xa3` | Release variable-size memory block |
| `TFN_GET_MPL` | `-0xa5` | Get variable-size memory block (waiting) |
| `TFN_PGET_MPL` | `-0xa6` | Get variable-size memory block (polling) |
| `TFN_TGET_MPL` | `-0xa7` | Get variable-size memory block (with timeout) |
| `TFN_REF_MPL` | `-0xa8` | Reference variable-size memory pool state |

### Alarm Handlers

| Constant | Value | Description |
|------|------|------|
| `TFN_CRE_ALM` | `-0xa9` | Create alarm handler |
| `TFN_DEL_ALM` | `-0xaa` | Delete alarm handler |
| `TFN_STA_ALM` | `-0xab` | Start alarm handler operation |
| `TFN_STP_ALM` | `-0xac` | Stop alarm handler operation |
| `TFN_REF_ALM` | `-0xad` | Reference alarm handler state |

### Overrun Handlers

| Constant | Value | Description |
|------|------|------|
| `TFN_DEF_OVR` | `-0xb1` | Define overrun handler |
| `TFN_STA_OVR` | `-0xb2` | Start overrun handler operation |
| `TFN_STP_OVR` | `-0xb3` | Stop overrun handler operation |
| `TFN_REF_OVR` | `-0xb4` | Reference overrun handler state |

### Creation with Automatic ID Assignment (acre_xxx)

| Constant | Value | Description |
|------|------|------|
| `TFN_ACRE_TSK` | `-0xc1` | Create task (automatic ID assignment) |
| `TFN_ACRE_SEM` | `-0xc2` | Create semaphore (automatic ID assignment) |
| `TFN_ACRE_FLG` | `-0xc3` | Create event flag (automatic ID assignment) |
| `TFN_ACRE_DTQ` | `-0xc4` | Create data queue (automatic ID assignment) |
| `TFN_ACRE_MBX` | `-0xc5` | Create mailbox (automatic ID assignment) |
| `TFN_ACRE_MTX` | `-0xc6` | Create mutex (automatic ID assignment) |
| `TFN_ACRE_MBF` | `-0xc7` | Create message buffer (automatic ID assignment) |
| `TFN_ACRE_POR` | `-0xc8` | Create rendezvous port (automatic ID assignment) |
| `TFN_ACRE_MPF` | `-0xc9` | Create fixed-size memory pool (automatic ID assignment) |
| `TFN_ACRE_MPL` | `-0xca` | Create variable-size memory pool (automatic ID assignment) |
| `TFN_ACRE_CYC` | `-0xcb` | Create cyclic handler (automatic ID assignment) |
| `TFN_ACRE_ALM` | `-0xcc` | Create alarm handler (automatic ID assignment) |
| `TFN_ACRE_ISR` | `-0xcd` | Create interrupt service routine (automatic ID assignment) |

### Extended Function Codes

| Constant | Value | Description |
|------|------|------|
| `TFN_EXD_PRINT` | `-0xe1` | Kernel printf (printk) |
| `TFN_EXD_TCPIP` | `-0xe2` | TCP/IP stack (extension) |
| `TFN_EXD_VGA_WRITE` | `-0xe3` | VGA text write (vga_write_at) |
| `TFN_EXD_VGA_DEC` | `-0xe4` | VGA decimal display (vga_write_dec_at) |
| `TFN_EXD_VGA_CLEAR` | `-0xe5` | VGA screen clear (vga_clear) |
| `TFN_EXD_VGA_FILL` | `-0xe6` | VGA rectangle fill (vga_fill_at) |
| `TFN_EXD_KEY_GETC` | `-0xe7` | Get keyboard character (key_getc) |
| `TFN_EXD_KEY_SETTASK` | `-0xe8` | Set keyboard task ID (set key_task_id) |
| `TFN_EXD_STACK_ALLOC` | `-0xe9` | Allocate task stack (tsk_stack_alloc) |

## API Function Declarations (Disabled by Conditional Compilation)

The header contains API function prototypes enclosed in `#if 0`.
The actual user API is provided by the library layer (`lib/`) as wrappers that go through the `int 0x80` syscall.

Main functions:
- Task management: `cre_tsk`, `del_tsk`, `act_tsk`, `sta_tsk`, `ext_tsk`, `exd_tsk`, `ter_tsk`, `chg_pri`, `get_pri`, `ref_tsk`, `ref_tst`
- Wakeup and waiting: `slp_tsk`, `tslp_tsk`, `wup_tsk`, `can_wup`, `rel_wai`, `sus_tsk`, `rsm_tsk`, `frsm_tsk`, `dly_tsk`
- CPU control: `loc_cpu`, `unl_cpu`
