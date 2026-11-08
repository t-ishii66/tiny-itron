# lib_int.c

Target file: `lib/lib_int.c`

## Overview

A file that provides the user library wrappers for the ITRON APIs related to interrupt management and system management. It includes ready queue operations, task ID retrieval, CPU locking, dispatch control, state reference (sense), interrupt handler / ISR management, service calls, CPU exception handlers, and kernel configuration / version reference. Only `sns_ctx` performs a direct check using assembly and does not go through a syscall.

Include files: `include/itron.h`, `include/config.h`, `i386/addr.h`

## Function Reference

### Ready Queue Operations (2 functions)

#### rot_rdq

```c
ER rot_rdq(PRI tskpri);
```

**Overview:** Rotates the ready queue of the specified priority.

**Arguments:**
- `tskpri` -- Priority to rotate

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_ROT_RDQ, tskpri)`.

---

#### irot_rdq (stub)

```c
ER irot_rdq(PRI tskpri);
```

**Overview:** Ready queue rotation for interrupt context.

**Arguments:**
- `tskpri` -- Priority to rotate

**Return value:** None (indeterminate value)

**Processing:** The function body is empty (not implemented).

---

### Task ID Retrieval (2 functions)

#### get_tid

```c
ER get_tid(ID* p_tskid);
```

**Overview:** Gets the ID of the currently running task.

**Arguments:**
- `p_tskid` -- Pointer to where the task ID is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_GET_TID, p_tskid)`.

---

#### iget_tid (stub)

```c
ER iget_tid(ID* p_tskid);
```

**Overview:** Task ID retrieval for interrupt context.

**Arguments:**
- `p_tskid` -- Pointer to where the task ID is stored

**Return value:** None (indeterminate value)

**Processing:** The function body is empty (not implemented).

---

### CPU Lock (4 functions)

#### loc_cpu

```c
ER loc_cpu(void);
```

**Overview:** Locks the CPU (disables interrupts).

**Arguments:** None

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_LOC_CPU)`. On the kernel side, `ccli()` is executed.

---

#### iloc_cpu (stub)

```c
ER iloc_cpu(void);
```

**Overview:** CPU lock for interrupt context.

**Arguments:** None

**Return value:** None (indeterminate value)

**Processing:** The function body is empty. A commented-out direct call to `sys_iloc_cpu()` remains.

---

#### unl_cpu

```c
ER unl_cpu(void);
```

**Overview:** Releases the CPU lock (enables interrupts).

**Arguments:** None

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_UNL_CPU)`. On the kernel side, `csti()` is executed.

---

#### iunl_cpu (stub)

```c
ER iunl_cpu(void);
```

**Overview:** CPU lock release for interrupt context.

**Arguments:** None

**Return value:** None (indeterminate value)

**Processing:** The function body is empty (not implemented).

---

### Dispatch Control (2 functions)

#### dis_dsp

```c
ER dis_dsp(void);
```

**Overview:** Disables dispatching.

**Arguments:** None

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DIS_DSP)`.

---

#### ena_dsp

```c
ER ena_dsp(void);
```

**Overview:** Enables dispatching.

**Arguments:** None

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_ENA_DSP)`.

---

### State Reference - sense (4 functions)

#### sns_ctx

```c
BOOL sns_ctx(void);
```

**Overview:** Determines whether the current context is a non-task context (interrupt context).

**Arguments:** None

**Return value:** `TRUE` -- CS != SEL_K32_C (user mode / Ring 3), `FALSE` -- CS == SEL_K32_C (kernel mode / Ring 0)

**Processing:** **Does not use a syscall.** It obtains the current CS selector via assembly with `get_cs()` and compares it with `SEL_K32_C` (0x20: kernel code segment). If CS is `SEL_K32_C`, it returns `FALSE`; otherwise it returns `TRUE`.

**Special notes:** In the ITRON specification, `sns_ctx` is a function that returns TRUE in a non-task context (inside an interrupt handler), but this implementation decides based on the Ring level of the CS selector: called in user mode (Ring 3) it always returns TRUE, and called in kernel mode (Ring 0) it always returns FALSE. Note that because user tasks run in Ring 3, TRUE is returned even when called from a task context. A commented-out `syscall(-TFN_SNS_CTX)` remains in the code.

---

#### sns_loc

```c
BOOL sns_loc(void);
```

**Overview:** Determines whether the CPU is in the locked state.

**Arguments:** None

**Return value:** `BOOL` -- `TRUE`: locked, `FALSE`: not locked

**Processing:** Calls `syscall(-TFN_SNS_LOC)`.

---

#### sns_dsp

```c
BOOL sns_dsp(void);
```

**Overview:** Determines whether dispatching is in the disabled state.

**Arguments:** None

**Return value:** `BOOL` -- `TRUE`: dispatching disabled, `FALSE`: dispatching enabled

**Processing:** Calls `syscall(-TFN_SNS_DSP)`.

---

#### sns_dpn

```c
BOOL sns_dpn(void);
```

**Overview:** Determines whether dispatching is in the pending state.

**Arguments:** None

**Return value:** `BOOL` -- `TRUE`: pending, `FALSE`: not pending

**Processing:** Calls `syscall(-TFN_SNS_DPN)`.

---

### System State Reference (1 function)

#### ref_sys

```c
ER ref_sys(T_RSYS* pk_rsys);
```

**Overview:** References the system state.

**Arguments:**
- `pk_rsys` -- Pointer to where the system state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_SYS, pk_rsys)`.

---

### Interrupt Handler / ISR Management (7 functions)

#### def_inh

```c
ER def_inh(INHNO inhno, T_DINH* pk_dinh);
```

**Overview:** Defines an interrupt handler.

**Arguments:**
- `inhno` -- Interrupt handler number
- `pk_dinh` -- Pointer to the interrupt handler definition packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEF_INH, inhno, pk_dinh)`.

---

#### cre_isr

```c
ER cre_isr(ID isrid, T_CISR* pk_cisr);
```

**Overview:** Creates an ISR (interrupt service routine).

**Arguments:**
- `isrid` -- ISR ID
- `pk_cisr` -- Pointer to the ISR creation packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_CRE_ISR, isrid, pk_cisr)`.

---

#### acre_isr

```c
ER_ID acre_isr(T_CISR* pk_cisr);
```

**Overview:** Creates an ISR with an automatically assigned ISR ID.

**Arguments:**
- `pk_cisr` -- Pointer to the ISR creation packet

**Return value:** `ER_ID` -- The created ISR ID, or an error code

**Processing:** Calls `syscall(-TFN_ACRE_ISR, pk_cisr)`.

---

#### del_isr

```c
ER del_isr(ID isrid);
```

**Overview:** Deletes an ISR.

**Arguments:**
- `isrid` -- ISR ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEL_ISR, isrid)`.

---

#### ref_isr

```c
ER ref_isr(ID isrid, T_RISR* pk_risr);
```

**Overview:** References the state of an ISR.

**Arguments:**
- `isrid` -- ISR ID
- `pk_risr` -- Pointer to where the ISR state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_ISR, isrid, pk_risr)`.

---

#### dis_int

```c
ER dis_int(INTNO intno);
```

**Overview:** Disables the specified interrupt.

**Arguments:**
- `intno` -- Interrupt number

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DIS_INT, intno)`.

---

#### ena_int

```c
ER ena_int(INTNO intno);
```

**Overview:** Enables the specified interrupt.

**Arguments:**
- `intno` -- Interrupt number

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_ENA_INT, intno)`.

---

### Service Calls (2 functions)

#### def_svc

```c
ER def_svc(FN fncd, T_DSVC* pk_dsvc);
```

**Overview:** Defines an extended service call routine.

**Arguments:**
- `fncd` -- Function code
- `pk_dsvc` -- Pointer to the service call definition packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEF_SVC, fncd, pk_dsvc)`.

---

#### cal_svc (stub / commented out)

```c
ER_UINT cal_svc(FN fncd, VP_INT par1, VP_INT par2, ...);
```

**Overview:** Invokes an extended service call.

**Arguments:**
- `fncd` -- Function code
- `par1`, `par2`, ... -- Parameters passed to the service call (variable arguments)

**Return value:** None (indeterminate value)

**Processing:** The function body is empty. A commented-out `syscall(-TFN_CAL_SVC, fncd, par1, par2)` remains in the code.

---

### CPU Exception Handlers (1 function)

#### def_exc

```c
ER def_exc(EXCNO excno, T_DEXC* pk_dexc);
```

**Overview:** Defines a CPU exception handler.

**Arguments:**
- `excno` -- Exception number
- `pk_dexc` -- Pointer to the exception handler definition packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEF_EXC, excno, pk_dexc)`.

---

### Kernel Configuration and Version Reference (2 functions)

#### ref_cfg

```c
ER ref_cfg(T_RCFG* pk_rcfg);
```

**Overview:** References the kernel configuration information.

**Arguments:**
- `pk_rcfg` -- Pointer to where the configuration information packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_CFG, pk_rcfg)`.

---

#### ref_ver

```c
ER ref_ver(T_RVER* pk_rver);
```

**Overview:** References the kernel version information.

**Arguments:**
- `pk_rver` -- Pointer to where the version information packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_VER, pk_rver)`.

## Notes

- 27 functions in total (including stubs).
- Ready queue: 2 functions. `irot_rdq` is an empty stub.
- Task ID: 2 functions. `iget_tid` is an empty stub.
- CPU lock: 4 functions. `iloc_cpu` and `iunl_cpu` are empty stubs.
- Dispatch: 2 functions.
- sense: 4 functions. Only `sns_ctx` does not use a syscall and checks the CS selector directly with assembly.
- System reference: 1 function.
- Interrupts: 7 functions (def_inh / cre_isr / acre_isr / del_isr / ref_isr / dis_int / ena_int).
- Service calls: 2 functions. `cal_svc` is commented out.
- Exceptions: 1 function.
- Configuration and version: 2 functions.
- `sns_ctx` uses `SEL_K32_C` (0x20), defined in `i386/addr.h`.
