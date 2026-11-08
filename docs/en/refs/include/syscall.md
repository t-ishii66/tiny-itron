# include/syscall.h - Syscall Constants

## Overview

A header file that defines syscall-related constants.
In the current implementation only one constant is defined, and it is not used for the actual syscall dispatch.

## Constants

| Constant | Value | Description |
|------|--------|------|
| `SC_CRE_TSK` | `0x1234` | Task creation syscall code |

## Remarks

The constant in this header is not used in the current kernel.
The actual syscall dispatch is based on the function codes defined in `itron.h` (`TFN_CRE_TSK` = `-0x05`, etc.).

The syscall flow:
1. A user task calls a wrapper function in `lib/`
2. The wrapper sets the function code in EAX and issues `int 0x80`
3. `c_intr_syscall` in `i386/syscall.c` dispatches to a kernel function based on the function code
4. The actual kernel function is called via the function table in `kernel/syscall.c`
