# sys_tex.c

Target file: `kernel/sys_tex.c` (header declarations are contained in `kernel/sys_tsk.h`)

## Overview

This file implements the system calls for the task exception handling feature. It provides definition of task exception handlers, raising exceptions, enabling/disabling exception handling, and referencing the exception state. When exceptions are enabled and there is a pending exception pattern, `stack_adjust()` is used to push a handler call frame onto the user stack, so that the exception handler runs when the task returns.

## Include Files

- `include/itron.h` -- ITRON type definitions
- `include/types.h` -- extended type definitions
- `include/config.h` -- kernel configuration constants
- `i386/proc.h` -- process management structures
- `kernel/types.h` -- kernel-internal type definitions
- `kernel/val.h` -- extern declarations of global variables

## Function Reference

### sys_def_tex

```c
ER sys_def_tex(W apic, ID tskid, T_DTEX* pk_dtex);
```

**Summary:** Defines a task exception handling routine.

**Arguments:**
- `apic` -- APIC ID (CPU number)
- `tskid` -- target task ID. `TSK_SELF` means the invoking task
- `pk_dtex` -- pointer to the exception handling definition packet. `NULL` removes the handler

**Return value:**
- `E_OK` -- normal completion
- `E_ID` -- invalid ID (`tskid` outside the range 1 ~ `MAX_TSKID`)
- `E_NOEXS` -- object not created (task state is `TTS_NON`)
- `E_OBJ` -- object state error (task state is `TTS_DMT`: dormant)

**Processing:**
1. If `tskid` is `TSK_SELF`, get the invoking task ID from `c_tskid[apic]`
2. Range check of `tskid` and task state check
3. If `pk_dtex` is `NULL`:
   - Clear `texatr`, `texrtn`, `exinf` of `tsk[tskid].tex` to `NULL`
   - Set `tsk[tskid].texstat` to `TTEX_DIS`
4. If `pk_dtex` is non-`NULL`:
   - Copy `texatr`, `texrtn`, `exinf` from `pk_dtex`

---

### sys_ras_tex

```c
ER sys_ras_tex(W apic, ID tskid, TEXPTN rasptn);
```

**Summary:** Requests task exception handling (sets an exception pattern).

**Arguments:**
- `apic` -- APIC ID
- `tskid` -- target task ID. `TSK_SELF` means the invoking task
- `rasptn` -- exception pattern to request (bit pattern)

**Return value:**
- `E_OK` -- normal completion
- `E_ID` -- invalid ID
- `E_NOEXS` -- object not created
- `E_OBJ` -- object state error (dormant, or exception handler not defined)
- `E_PAR` -- parameter error (`rasptn` is 0)

**Processing:**
1. Resolve `tskid` and range check
2. Check task state and existence of the exception handler
3. If `rasptn` is 0, return `E_PAR`
4. Add to the pending exception pattern by OR with `tsk[tskid].pndptn |= rasptn`

---

### sys_iras_tex

```c
ER sys_iras_tex(W apic, ID tskid, TEXPTN rasptn);
```

**Summary:** Task exception handling request for the interrupt context.

**Arguments:**
- `apic` -- APIC ID
- `tskid` -- target task ID
- `rasptn` -- exception pattern to request

**Return value:** Same as `sys_ras_tex()`

**Processing:** Calls `sys_ras_tex(apic, tskid, rasptn)` as-is.

---

### sys_dis_tex

```c
ER sys_dis_tex(W apic);
```

**Summary:** Disables task exception handling.

**Arguments:**
- `apic` -- APIC ID

**Return value:**
- `E_OK` -- normal completion
- `E_OBJ` -- object state error (exception handler not defined)

**Processing:**
1. Get the invoking task ID from `c_tskid[apic]`
2. If the exception handler (`texrtn`) is `NULL`, return `E_OBJ`
3. Set `tsk[tskid].texstat = TTEX_DIS`

---

### sys_ena_tex

```c
ER sys_ena_tex(W apic);
```

**Summary:** Enables task exception handling. If there is a pending exception, starts the handler immediately.

**Arguments:**
- `apic` -- APIC ID

**Return value:**
- `E_OK` -- normal completion
- `E_OBJ` -- object state error (exception handler not defined)

**Processing:**
1. Get the invoking task ID from `c_tskid[apic]`
2. If the exception handler is `NULL`, return `E_OBJ`
3. Set `tsk[tskid].texstat = TTEX_ENA`
4. If `tsk[tskid].pndptn` is non-zero (there is a pending exception):
   - Call `stack_adjust(apic, texrtn, pndptn, exinf)` to push a handler frame onto the user stack
   - Clear `tsk[tskid].pndptn = 0`

---

### sys_sns_tex

```c
BOOL sys_sns_tex(W apic);
```

**Summary:** References the disabled state of task exception handling.

**Arguments:**
- `apic` -- APIC ID

**Return value:** `TRUE` -- exception handling disabled, `FALSE` -- exception handling enabled

**Processing:** Returns `TRUE` if `tsk[c_tskid[apic]].texstat` is `TTEX_DIS`, otherwise `FALSE`.

---

### sys_ref_tex

```c
ER sys_ref_tex(W apic, ID tskid, T_RTEX* pk_rtex);
```

**Summary:** References the state of task exception handling.

**Arguments:**
- `apic` -- APIC ID
- `tskid` -- target task ID. `TSK_SELF` means the invoking task
- `pk_rtex` -- pointer to the destination for the exception state packet

**Return value:**
- (implicitly equivalent to `E_OK`, but the `return` statement is missing)
- `E_ID` -- invalid ID
- `E_NOEXS` -- object not created
- `E_OBJ` -- object state error (dormant, or exception handler not defined)

**Processing:**
1. Resolve `tskid` and range check
2. Set `tsk[tskid].texstat` into `pk_rtex->texstat`
3. Set `tsk[tskid].pndptn` into `pk_rtex->pndptn`

**Caveat:** Because the `return` statement for normal completion is missing, an indeterminate value is returned (bug).

---

### check_tex

```c
void check_tex(W apic);
```

**Summary:** Processes pending task exceptions. If exception handling is enabled and there is a pending pattern, starts the exception handler.

**Arguments:**
- `apic` -- APIC ID

**Return value:** None

**Processing:**
1. Get the invoking task ID from `c_tskid[apic]`
2. If `pndptn` is non-zero and `texstat` is `TTEX_ENA`:
   - Change `texstat` to `TTEX_DIS` (to prevent recursion)
   - Call `stack_adjust(apic, texrtn, pndptn, exinf)`
   - Clear `pndptn` to 0

## Notes

- `stack_adjust()` is an architecture-dependent function declared in `i386/proc.h`, which builds the exception handler's call frame on the user stack. The mechanism is that the handler runs on return from the syscall.
- The exception pattern (`TEXPTN`) is a 32-bit bit pattern (`TBIT_TEXPTN=32`, defined in `include/config.h`). `ras_tex` accumulates by OR, and it is cleared when the handler runs.
- `check_tex()` changes `texstat` to `TTEX_DIS` before starting the handler. This prevents recursive exceptions from being raised from within the exception handler.
- The header declarations (`sys_def_tex`, `sys_ras_tex`, etc.) are contained in `kernel/sys_tsk.h`. There is no separate `sys_tex.h`.
