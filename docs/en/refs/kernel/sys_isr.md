# sys_isr.c / sys_isr.h

Target files: `kernel/sys_isr.c`, `kernel/sys_isr.h`

## Overview

This file implements interrupt handler management, ISR (Interrupt Service Routine) management, service call management, CPU exception handler management, and referencing of kernel configuration and version information. `isr_init()` is called during kernel initialization and initializes the ISR chains, the service call table, and the exception handler table.

## Global Variables

| Variable | Type | Description |
|------|----|------|
| `isr_top[]` | `T_LINK[MAX_INHID+1]` | ISR queue heads per interrupt number (doubly linked lists) |
| `isr[]` | `T_ISR[]` | ISR management block array (up to `MAX_ISRID`=15 entries, 0-15) |
| `inh[]` | `T_INH[]` | Interrupt handler table (up to `MAX_INHID`=16 entries) |
| `svc[]` | `T_SVC[]` | Service call table (up to `MAX_FNCD`=16 entries) |
| `exc[]` | `T_EXC[]` | CPU exception handler table (up to `MAX_EXC`=15 entries, 0-15) |

## Function Reference

### isr_init

```c
void isr_init(void);
```

**Summary:** Initializes the ISR chains, the interrupt handler table, the service call table, and the exception handler table.

**Arguments:** None

**Return value:** None

**Processing:**
1. Initialize each element of `isr_top[0..MAX_INHID]` as a self-referencing link (empty list)
2. Clear `inhatr` and `inthdr` of `inh[0..MAX_INHID]` to 0
3. Clear the `act` flag of `isr[0..MAX_ISRID]` to 0
4. Call `svc_init()` to initialize the service call table
5. Call `exc_init()` to initialize the exception handler table

**Caveat:** In the source code, `svc_init()` and `exc_init()` are defined as functions separate from `isr_init()`, and whether they are called from `isr_init()` during kernel initialization depends on the implementation of the caller.

---

### sys_def_inh

```c
ER sys_def_inh(W apic, INHNO inhno, T_DINH* pk_dinh);
```

**Summary:** Defines (registers) an interrupt handler.

**Arguments:**
- `apic` -- APIC ID (CPU number)
- `inhno` -- interrupt handler number (0 ~ `MAX_INHID`)
- `pk_dinh` -- pointer to the interrupt handler definition packet

**Return value:**
- `E_OK` -- normal completion
- `E_PAR` -- parameter error (`inhno` out of range)

**Processing:**
1. Range check of `inhno` (0 ~ `MAX_INHID`)
2. Set `pk_dinh->inhatr` into `inh[inhno].inhatr`
3. Set `pk_dinh->inthdr` into `inh[inhno].inthdr`

---

### sys_cre_isr

```c
ER sys_cre_isr(W apic, ID isrid, T_CISR* pk_cisr);
```

**Summary:** Creates an ISR (interrupt service routine) and inserts it into the queue of the specified interrupt number.

**Arguments:**
- `apic` -- APIC ID
- `isrid` -- ISR ID (0 ~ `MAX_ISRID`)
- `pk_cisr` -- pointer to the ISR creation packet (contains `isratr`, `exinf`, `intno`, `isr`)

**Return value:**
- `E_OK` -- normal completion
- `E_ID` -- invalid ID (`isrid` out of range)
- `E_OBJ` -- object state error (an ISR with the specified ID already exists)

**Processing:**
1. Range check of `isrid`
2. If `isr[isrid].act` is 1 (existing), return `E_OBJ`
3. Copy `isratr`, `exinf`, `intno`, `isr` from `pk_cisr`
4. Insert in FIFO order into the queue `isr_top[intno]` with `ins_fifo()`
5. Set `isr[isrid].act = 1`

---

### sys_acre_isr

```c
ER_ID sys_acre_isr(W apic, T_CISR* pk_cisr);
```

**Summary:** Creates an ISR with an automatically assigned ISR ID.

**Arguments:**
- `apic` -- APIC ID
- `pk_cisr` -- pointer to the ISR creation packet

**Return value:** The created ISR ID, or an error code

**Processing:** The current implementation is an empty function (not implemented).

---

### sys_del_isr

```c
ER sys_del_isr(W apic, ID isrid);
```

**Summary:** Deletes an ISR.

**Arguments:**
- `apic` -- APIC ID
- `isrid` -- ISR ID to delete

**Return value:**
- `E_OK` -- normal completion
- `E_ID` -- invalid ID
- `E_NOEXS` -- object not created

**Processing:**
1. Range check of `isrid`
2. If `isr[isrid].act` is 0, return `E_NOEXS`
3. Remove the link from the queue with `wlink_rem()`
4. Set `isr[isrid].act = 0`

---

### sys_ref_isr

```c
ER sys_ref_isr(W apic, ID isrid, T_RISR* pk_risr);
```

**Summary:** References the state of an ISR.

**Arguments:**
- `apic` -- APIC ID
- `isrid` -- ISR ID to reference
- `pk_risr` -- pointer to the destination for the ISR state packet

**Return value:**
- `E_OK` -- normal completion
- `E_ID` -- invalid ID
- `E_NOEXS` -- object not created

**Processing:** Performs the range check and existence check, but actually writing the data is not implemented (the comment `/* (^^; */` is present).

---

### sys_dis_int

```c
ER sys_dis_int(W apic, INTNO intno);
```

**Summary:** Disables (masks) the specified interrupt.

**Arguments:**
- `apic` -- APIC ID
- `intno` -- interrupt number

**Return value:** `E_OK` -- normal completion

**Processing:** Calls `irq_mask_on(intno)` to mask the corresponding bit in the PIC (i8259).

---

### sys_ena_int

```c
ER sys_ena_int(W apic, INTNO intno);
```

**Summary:** Enables (unmasks) the specified interrupt.

**Arguments:**
- `apic` -- APIC ID
- `intno` -- interrupt number

**Return value:** `E_OK` -- normal completion

**Processing:** Calls `irq_mask_off(intno)` to unmask the corresponding bit in the PIC.

---

### svc_init

```c
void svc_init(void);
```

**Summary:** Initializes the service call table.

**Arguments:** None

**Return value:** None

**Processing:** Clears the `act` flag of `svc[1..MAX_FNCD]` to 0. Index 0 is not used (1-based).

---

### sys_def_svc

```c
ER sys_def_svc(W apic, FN fncd, T_DSVC* pk_dsvc);
```

**Summary:** Defines an extended service call routine.

**Arguments:**
- `apic` -- APIC ID
- `fncd` -- function code (1 ~ `MAX_FNCD`)
- `pk_dsvc` -- pointer to the service call definition packet

**Return value:**
- `E_OK` -- normal completion
- `E_PAR` -- parameter error (`fncd` out of range)

**Processing:**
1. Range check of `fncd` (1 ~ `MAX_FNCD`)
2. Set `pk_dsvc->svcatr` into `svc[fncd].svcatr`
3. Set `pk_dsvc->svcrtn` into `svc[fncd].svcrtn`
4. Set `svc[fncd].act = 1`

---

### sys_cal_svc

```c
ER_UINT sys_cal_svc(W apic, FN fncd, VP_INT par1, VP_INT par2, ...);
```

**Summary:** Invokes an extended service call.

**Arguments:**
- `apic` -- APIC ID
- `fncd` -- function code
- `par1`, `par2`, ... -- parameters passed to the service call (variable arguments)

**Return value:** The return value of the service routine

**Processing:** The current implementation is an empty function (not implemented).

---

### exc_init

```c
void exc_init(void);
```

**Summary:** Initializes the CPU exception handler table.

**Arguments:** None

**Return value:** None

**Processing:** Clears `exchdr` of `exc[0..MAX_EXC]` to 0.

---

### sys_def_exc

```c
ER sys_def_exc(W apic, EXCNO excno, T_DEXC* pk_dexc);
```

**Summary:** Defines a CPU exception handler.

**Arguments:**
- `apic` -- APIC ID
- `excno` -- exception number (0 ~ `MAX_EXC`)
- `pk_dexc` -- pointer to the exception handler definition packet

**Return value:**
- `E_OK` -- normal completion
- `E_PAR` -- parameter error (`excno` out of range)

**Processing:**
1. Range check of `excno` (0 ~ `MAX_EXC`)
2. Set `pk_dexc->excatr` into `exc[excno].excatr`
3. Set `pk_dexc->exchdr` into `exc[excno].exchdr`

---

### sys_ref_cfg

```c
ER sys_ref_cfg(W apic, T_RCFG* pk_rcfg);
```

**Summary:** References kernel configuration information.

**Arguments:**
- `apic` -- APIC ID
- `pk_rcfg` -- pointer to the destination for the configuration information packet

**Return value:** Error code

**Processing:** The current implementation is an empty function (not implemented).

---

### sys_ref_ver

```c
ER sys_ref_ver(W apic, T_RVER* pk_rver);
```

**Summary:** References kernel version information.

**Arguments:**
- `apic` -- APIC ID
- `pk_rver` -- pointer to the destination for the version information packet

**Return value:** None (the `return` statement for the return value is missing)

**Processing:**
1. Set `TKERNEL_MAKER` (0x0000) into `pk_rver->maker`
2. Set `TKERNEL_PRID` (0x0001) into `pk_rver->prid`
3. Set `TKERNEL_SPVER` (0x5400 = Micro ITRON v4.0.0) into `pk_rver->spver`
4. Set `TKERNEL_PRVER` (0x0000 = version 0.0.0) into `pk_rver->prver`
5. Clear `pk_rver->prno[0..3]` to `'\0'`

## Notes

- Multiple ISRs can be registered for a single interrupt number. ISRs are managed in a doubly linked list headed by `isr_top[intno]` and are registered in FIFO order.
- The interrupt handler (`def_inh`) and the ISR (`cre_isr`) are separate mechanisms. `def_inh` sets a handler directly for an interrupt number, while `cre_isr` adds an ISR to a queue.
- Because there is no `return` statement for the return value of `sys_ref_ver`, an indeterminate value may be returned (bug).
- `MAX_INHID=16`, `MAX_ISRID=15`, `MAX_FNCD=16`, `MAX_EXC=15` are defined in `include/config.h`.
