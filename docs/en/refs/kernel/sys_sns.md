# sys_sns.c / sys_sns.h

Target files: `kernel/sys_sns.c`, `kernel/sys_sns.h`

## Overview

A stub file for state-reference (sense) functions and CPU lock functions. The actual implementation lives in `kernel/sys_rdq.c`. This file exists for organizational classification purposes, and the header file provides only the extern declarations of `sys_loc_cpu` and `sys_unl_cpu`.

## File Contents

### sys_sns.c

```c
/* sys_sns.c - stub file. Actual implementations in sys_rdq.c */
```

The source file consists only of a copyright notice and a comment indicating that it is a stub. It contains no function implementations.

### sys_sns.h

```c
ER sys_loc_cpu(W);
ER sys_unl_cpu(W);
```

The header file contains only two function declarations: `sys_loc_cpu` and `sys_unl_cpu`. No header guard is used.

## Related Implementation

The following functions are implemented in `kernel/sys_rdq.c`. See [sys_rdq.md](sys_rdq.md) for details.

| Function | Return value | Description |
|------|--------|------|
| `sys_loc_cpu(W)` | `ER` | CPU lock (disables interrupts via `ccli()`) |
| `sys_unl_cpu(W)` | `ER` | CPU unlock (enables interrupts via `csti()`) |
| `sys_sns_ctx(W)` | `BOOL` | Non-task context check (stub that always returns `FALSE`) |
| `sys_sns_loc(W)` | `BOOL` | CPU lock state check |
| `sys_sns_dsp(W)` | `BOOL` | Dispatch-disabled state check |
| `sys_sns_dpn(W)` | `BOOL` | Dispatch-pending state check (stub that always returns `FALSE`) |

## Notes

- `sys_sns.h` declares only `sys_loc_cpu` and `sys_unl_cpu`, but these functions are also declared in `sys_rdq.h`. If you include one of the headers, the other is unnecessary.
- `sys_rdq.h` also contains the declarations of all sense functions (`sys_sns_ctx`, `sys_sns_loc`, `sys_sns_dsp`, `sys_sns_dpn`) and `sys_ref_sys`, providing the complete set of declarations.
- This separation appears to be based on the module classification of the ITRON specification (system state management), but in the implementation everything is consolidated into `sys_rdq.c`.
