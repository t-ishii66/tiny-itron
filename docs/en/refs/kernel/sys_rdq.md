# sys_rdq.c / sys_rdq.h

Target files: `kernel/sys_rdq.c`, `kernel/sys_rdq.h`

## Overview

This file implements the ready queue operation and system management system calls. It includes rotating a task ready queue, getting the current task ID, CPU lock/unlock, dispatch disable/enable, and various state-reference (sense) functions. The first argument `W apic` of every function is the caller's APIC ID (CPU number), set automatically by the syscall handler.

## Global Variables (Referenced)

| Variable | Type | Description |
|------|----|------|
| `c_tskid[]` | `ID[]` | Currently running task ID per CPU |
| `tsk[]` | `T_TSK[]` | Task management block array |
| `dispatch_stat` | `int` | Dispatch state (`DISPATCH_ENABLE` / `DISPATCH_DISABLE`) |
| `cpu_stat` | `int` | CPU lock state (`CPU_LOCK` / `CPU_UNLOCK`) |

## Function Reference

### sys_rot_rdq

```c
ER sys_rot_rdq(W apic, PRI tskpri);
```

**Summary:** Rotates the ready queue of the specified priority.

**Arguments:**
- `apic` -- APIC ID (CPU number)
- `tskpri` -- priority to rotate. If `TPRI_SELF`, the base priority of the invoking task is used

**Return value:** `E_OK` -- normal completion

**Processing:**
1. If `tskpri` is `TPRI_SELF`, get the invoking task's base priority from `tsk[c_tskid[apic]].tskbpri`
2. Remove the current task from the ready queue with `sched_rem()`
3. Re-insert it at the tail of the ready queue of the same priority with `sched_ins()`
4. Return `E_OK`

---

### sys_irot_rdq

```c
ER sys_irot_rdq(W apic, PRI tskpri);
```

**Summary:** Ready queue rotation for the interrupt context (non-task context version).

**Arguments:**
- `apic` -- APIC ID
- `tskpri` -- priority to rotate

**Return value:** `E_OK` -- normal completion

**Processing:** The current implementation is a stub; it does nothing and returns `E_OK`.

---

### sys_get_tid

```c
ER sys_get_tid(W apic, ID* p_tskid);
```

**Summary:** Gets the ID of the currently running task.

**Arguments:**
- `apic` -- APIC ID (CPU number)
- `p_tskid` -- pointer to the destination for the task ID

**Return value:** `E_OK` -- normal completion

**Processing:** Writes the value of `c_tskid[apic]` into `*p_tskid`. Because each CPU has its own independent current task ID, the APIC ID is used as the index.

---

### sys_iget_tid

```c
ER sys_iget_tid(W apic, ID* p_tskid);
```

**Summary:** Task ID retrieval for the interrupt context (non-task context version).

**Arguments:**
- `apic` -- APIC ID
- `p_tskid` -- pointer to the destination for the task ID

**Return value:** `E_OK` -- normal completion

**Processing:** The current implementation is a stub; it does nothing and returns `E_OK`. Nothing is written to `p_tskid`.

---

### sys_loc_cpu

```c
ER sys_loc_cpu(W apic);
```

**Summary:** Locks the CPU (disables interrupts).

**Arguments:**
- `apic` -- APIC ID

**Return value:** `E_OK` -- normal completion

**Processing:** Calls `ccli()` to disable interrupts. Usable only in Ring 0 (kernel mode). If called from Ring 3, a #GP exception occurs.

---

### sys_iloc_cpu

```c
ER sys_iloc_cpu(W apic);
```

**Summary:** CPU lock for the interrupt context (non-task context version).

**Arguments:**
- `apic` -- APIC ID

**Return value:** `E_OK` -- normal completion

**Processing:** The current implementation is a stub; it does nothing and returns `E_OK`.

---

### sys_unl_cpu

```c
ER sys_unl_cpu(W apic);
```

**Summary:** Releases the CPU lock (enables interrupts).

**Arguments:**
- `apic` -- APIC ID

**Return value:** `E_OK` -- normal completion

**Processing:** Calls `csti()` to enable interrupts.

---

### sys_iunl_cpu

```c
ER sys_iunl_cpu(W apic);
```

**Summary:** CPU lock release for the interrupt context (non-task context version).

**Arguments:**
- `apic` -- APIC ID

**Return value:** `E_OK` -- normal completion

**Processing:** The current implementation is a stub; it does nothing and returns `E_OK`.

---

### sys_dis_dsp

```c
ER sys_dis_dsp(W apic);
```

**Summary:** Disables dispatching.

**Arguments:**
- `apic` -- APIC ID

**Return value:** `E_OK` -- normal completion

**Processing:** Sets the global variable `dispatch_stat` to `DISPATCH_DISABLE` (value: 2). While dispatching is disabled, task switching is suppressed.

---

### sys_ena_dsp

```c
ER sys_ena_dsp(W apic);
```

**Summary:** Enables dispatching.

**Arguments:**
- `apic` -- APIC ID

**Return value:** `E_OK` -- normal completion

**Processing:** Sets the global variable `dispatch_stat` to `DISPATCH_ENABLE` (value: 1).

---

### sys_sns_ctx

```c
BOOL sys_sns_ctx(W apic);
```

**Summary:** Determines whether the current context is a non-task context (interrupt context).

**Arguments:**
- `apic` -- APIC ID

**Return value:** `TRUE` -- non-task context, `FALSE` -- task context

**Processing:** The current implementation always returns `FALSE` (stub). The library-side `sns_ctx()` is implemented by checking the CS selector in assembly.

---

### sys_sns_loc

```c
BOOL sys_sns_loc(W apic);
```

**Summary:** Determines whether the CPU is in the locked state.

**Arguments:**
- `apic` -- APIC ID

**Return value:** `TRUE` -- CPU locked, `FALSE` -- not locked

**Processing:** Returns `TRUE` if the global variable `cpu_stat` is `CPU_LOCK` (value: 1), otherwise `FALSE`.

---

### sys_sns_dsp

```c
BOOL sys_sns_dsp(W apic);
```

**Summary:** Determines whether dispatching is in the disabled state.

**Arguments:**
- `apic` -- APIC ID

**Return value:** `TRUE` -- dispatching disabled, `FALSE` -- dispatching enabled

**Processing:** Returns `TRUE` if the global variable `dispatch_stat` is `DISPATCH_DISABLE` (value: 2), otherwise `FALSE`.

---

### sys_sns_dpn

```c
BOOL sys_sns_dpn(W apic);
```

**Summary:** Determines whether dispatching is in the pending state.

**Arguments:**
- `apic` -- APIC ID

**Return value:** `TRUE` -- dispatch pending, `FALSE` -- not pending

**Processing:** The current implementation always returns `FALSE` (stub).

---

### sys_ref_sys

```c
ER sys_ref_sys(W apic, T_RSYS* pk_rsys);
```

**Summary:** References the system state.

**Arguments:**
- `apic` -- APIC ID
- `pk_rsys` -- pointer to the destination for the system state packet

**Return value:** `E_OK` -- normal completion

**Processing:** The current implementation is a stub; it returns `E_OK` without writing to `pk_rsys`.

## Notes

- `sys_rot_rdq` removes and re-inserts the current task, but does not call `sched_next_tsk()` (which would set up a dispatch trigger). The comment `/* dispatch ! */` is present, but the actual dispatch processing is not implemented.
- The functions with the `i` prefix (`sys_irot_rdq`, `sys_iget_tid`, `sys_iloc_cpu`, `sys_iunl_cpu`) are the non-task context versions for calling from within interrupt handlers, but at present they are all stub implementations (they only return `E_OK`).
- Constants defined in `sched.h`: `CPU_LOCK=1`, `CPU_UNLOCK=2`, `DISPATCH_ENABLE=1`, `DISPATCH_DISABLE=2`, `DISPATCH_SUSPEND=3`.
