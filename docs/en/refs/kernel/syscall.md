# syscall.c / syscallP.h

Target files: `kernel/syscall.c`, `kernel/syscallP.h`

## Overview

Implementation of the system call dispatch table and the dispatcher. It receives system calls (syscalls) from user tasks and dispatches them to the corresponding internal kernel function based on the function code (sysid). It has 234 entries for all system calls of the ITRON specification (task management, synchronization and communication, memory management, timers, interrupt management, etc.) and a stub table for the TCP/IP extension. The handlers for the non-ITRON extended syscalls are implemented in `kernel/sys_exd.c`, and their extern prototypes are declared at the top of `syscallP.h`.

## Constants and Macros

| Constant | Defined in | Value | Description |
|------|--------|----|------|
| TFN_EXD_TCPIP | include/itron.h | -0xe2 | TCP/IP extension function code. When this value is given, dispatch branches to the tcpip table |
| TFN_TCP_CRE_REP | syscallP.h | -0x201 | Base for computing offsets into the TCP/IP table |

## Structures and Types

### syscall_entry

```c
struct syscall_entry {
    ER (*func)();
};
```

**Description:** An entry in the system call dispatch table. Each entry holds a single pointer to the corresponding kernel function. The function pointer type is declared as `ER (*)()` (no argument type checking), and since the actual functions differ in the number and types of their arguments, casts are applied in some entries.

## Global Variables

### syscall_entry[]

| Variable | Type | Description |
|--------|-----|------|
| `syscall_entry[]` | `struct syscall_entry[234]` | Main dispatch table. Indices 0x00–0xe9 |

Main mappings:

| Range | Category | Representative entries |
|------|---------|-----------------|
| 0x00-0x04 | Reserved | sys_dummy (unused) |
| 0x05-0x20 | Task management | sys_cre_tsk(0x05), sys_act_tsk(0x07), sys_slp_tsk(0x11), sys_wup_tsk(0x13), sys_dly_tsk(0x19) |
| 0x21-0x28 | Semaphore | sys_cre_sem(0x21), sys_sig_sem(0x23), sys_wai_sem(0x25), sys_pol_sem(0x26) |
| 0x29-0x30 | Event flag | sys_cre_flg(0x29), sys_set_flg(0x2b), sys_wai_flg(0x2d) |
| 0x31-0x3c | Data queue | sys_cre_dtq(0x31), sys_snd_dtq(0x35), sys_psnd_dtq(0x36), sys_rcv_dtq(0x39), sys_prcv_dtq(0x3a) |
| 0x3d-0x44 | Mailbox | sys_cre_mbx(0x3d), sys_snd_mbx(0x3f), sys_rcv_mbx(0x41) |
| 0x45-0x4c | Fixed-size memory pool | sys_cre_mpf(0x45), sys_get_mpf(0x49), sys_rel_mpf(0x47) |
| 0x4d-0x4e | System time | sys_set_tim(0x4d), sys_get_tim(0x4e) |
| 0x4f-0x53 | Cyclic handler | sys_cre_cyc(0x4f), sys_sta_cyc(0x51), sys_stp_cyc(0x52) |
| 0x55-0x61 | System state / RDQ | sys_rot_rdq(0x55), sys_get_tid(0x56), sys_loc_cpu(0x59), sys_sns_ctx(0x5d) |
| 0x65-0x6a | Interrupt management | sys_def_inh(0x65), sys_cre_isr(0x66), sys_dis_int(0x69), sys_ena_int(0x6a) |
| 0x6d-0x70 | Extended SVC / exception / reference | sys_def_svc(0x6d), sys_def_exc(0x6e), sys_ref_cfg(0x6f), sys_ref_ver(0x70) |
| 0x71-0x7d | Calls from interrupts (i-API) | sys_iact_tsk(0x71), iwup_tsk(0x72), ipsnd_dtq(0x77), sys_isig_tim(0x7d) |
| 0x81-0x88 | Mutex | sys_cre_mtx(0x81), sys_loc_mtx(0x85), sys_unl_mtx(0x83) |
| 0x89-0x94 | Message buffer | sys_cre_mbf(0x89), sys_snd_mbf(0x8d), sys_rcv_mbf(0x91) |
| 0x95-0x9f | Rendezvous | sys_cre_por(0x95), sys_cal_por(0x97), sys_acp_por(0x99), sys_rpl_rdv(0x9d) |
| 0xa1-0xa8 | Variable-size memory pool | sys_cre_mpl(0xa1), sys_get_mpl(0xa5), sys_rel_mpl(0xa3) |
| 0xa9-0xad | Alarm handler | sys_cre_alm(0xa9), sys_sta_alm(0xab), sys_stp_alm(0xac) |
| 0xb1-0xb4 | Overrun handler | sys_def_ovr(0xb1), sys_sta_ovr(0xb2), sys_stp_ovr(0xb3) |
| 0xc1-0xcd | Creation with automatic ID assignment (acre) | sys_acre_tsk(0xc1), sys_acre_sem(0xc2), sys_acre_flg(0xc3), ... |
| 0xe1 | printf (implementation-dependent) | sys_printf |
| 0xe2 | TCP/IP extension branch | sys_dummy |
| 0xe3-0xe9 | Non-ITRON extensions | sys_vga_write_at(0xe3), sys_vga_write_dec_at(0xe4), sys_vga_clear(0xe5), sys_vga_fill_at(0xe6), sys_key_getc_sc(0xe7), sys_key_set_task(0xe8), sys_stack_alloc_sc(0xe9) |

### syscall_tcpip_entry[]

| Variable | Type | Description |
|--------|-----|------|
| `syscall_tcpip_entry[]` | `struct syscall_entry[39]` | Dispatch table for the TCP/IP extension (all entries are sys_dummy) |

| Range | Category | Description |
|------|---------|------|
| 0x201-0x213 | TCP | tcp_cre_rep, tcp_del_rep, tcp_cre_cep, ..., tcp_get_opt (all stubs) |
| 0x221-0x227 | UDP | udp_cre_cep, udp_del_cep, ..., udp_get_opt (all stubs) |

## Function Reference

### itron_syscall

```c
W itron_syscall(unsigned long apic, unsigned long sysid, unsigned long arg1,
    unsigned long arg2, unsigned long arg3, unsigned long arg4,
    unsigned long arg5, unsigned long arg6);
```

**Summary:** The main system call dispatcher. Called from the interrupt handler (c_intr_syscall), it executes the appropriate kernel function based on the function code.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `apic` | `unsigned long` | APIC ID of the calling CPU (0 or 1) |
| `sysid` | `unsigned long` | System call function code (already converted to a positive value). Corresponds to the absolute value of the TFN_* constants in itron.h |
| `arg1`–`arg6` | `unsigned long` | System call arguments (up to 6. Depends on the specification of the handler being called) |

**Return value:** `W` (INT) -- the return value of the called kernel function (usually an ER-type error code)

**Processing:**

1. If `sysid == -TFN_EXD_TCPIP` (0xe2):
   - Handle it as a TCP/IP extension. Compute the offset from TFN_TCP_CRE_REP using arg1 and use it as the index into `syscall_tcpip_entry[]`
   - Shift the arguments by one (arg2–arg6) and call the handler
2. Otherwise:
   - Use `sysid` directly as the index into `syscall_entry[]`
   - Pass apic and arg1–arg6 to the handler as-is

**Called from:** `c_intr_syscall()` (i386/interrupt.c) -- the C part of the syscall interrupt handler

**Caveats:**
- sysid is the positive value obtained by inverting the sign of the TFN_* constants in itron.h. Example: TFN_CRE_TSK = -0x05 → sysid = 0x05
- No bounds check is performed for indices outside the table range
- The return value is written by c_intr_syscall into `regs->eax` (the pt_regs frame on the per-task kernel stack), and returned to user space via RESTORE_ALL + iret

---

### sys_dummy

```c
ER sys_dummy(void);
```

**Summary:** Stub function for unimplemented system calls.

**Arguments:** None (called with variable arguments, which are ignored)

**Return value:** `E_NOSPT` (-17) -- not-supported error

**Processing:** Does nothing and returns E_NOSPT.

**Called from:** Called from the unimplemented entries of syscall_entry[] and syscall_tcpip_entry[].

**Caveats:**
- When an unimplemented system call is invoked, E_NOSPT is returned.

## Notes

### Dispatch Flow

```
User task (Ring 3)
  ↓ lcall SEL_SYSCALL (via call gate)
intr.s: intr_syscall → SAVE_ALL (saves registers on the per-task kernel stack)
  ↓ builds pt_regs* from the stack
c_intr_syscall(pt_regs*)
  ↓ gets sysid, unpacks arguments
itron_syscall(apic, sysid, args...)
  ↓ table lookup
sys_xxx_yyy(apic, args...)
  ↓ return value
c_intr_syscall: writes into regs->eax
  ↓ RESTORE_ALL + iret
Return to user task (Ring 3)
```

### Calls from Interrupts (i-API)

The entries 0x71–0x7d correspond to APIs called from within interrupt handlers (i-API). Unlike regular system calls, they are designed to be safely callable from an interrupt context. Example: `ipsnd_dtq` (0x7a) is used by the keyboard ISR to send characters to kbd_task via a DTQ.

### TCP/IP Extension

The TCP/IP functionality is excluded from the current build, and all entries of `syscall_tcpip_entry[]` are `sys_dummy` stubs. Only the table structure is kept, for future extension.
