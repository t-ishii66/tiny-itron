# lib_tim.c

Target file: `lib/lib_tim.c`

## Overview

A file that provides the user library wrappers for the ITRON APIs related to time management. It includes setting and getting the system time, creating and controlling cyclic handlers, creating and controlling alarm handlers, and defining and controlling overrun handlers. All functions call the kernel's system call handlers through `syscall()`.

## Function Reference

### System Time (3 functions)

#### set_tim

```c
ER set_tim(SYSTIM* p_systim);
```

**Overview:** Sets the system time.

**Arguments:**
- `p_systim` -- Pointer to the system time to set

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_SET_TIM, p_systim)`.

---

#### get_tim

```c
ER get_tim(SYSTIM* p_systim);
```

**Overview:** Gets the system time.

**Arguments:**
- `p_systim` -- Pointer to where the system time is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_GET_TIM, p_systim)`.

---

#### isig_tim (stub)

```c
ER isig_tim(void);
```

**Overview:** Supplies a time tick (called from an interrupt handler).

**Arguments:** None

**Return value:** None (indeterminate value)

**Processing:** The function body is empty (not implemented). Normally, it is used to trigger the kernel's time tick processing from the timer interrupt handler.

---

### Cyclic Handlers (6 functions)

#### cre_cyc

```c
ER cre_cyc(ID cycid, T_CCYC* pk_ccyc);
```

**Overview:** Creates a cyclic handler.

**Arguments:**
- `cycid` -- Cyclic handler ID
- `pk_ccyc` -- Pointer to the cyclic handler creation packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_CRE_CYC, cycid, pk_ccyc)`.

---

#### acre_cyc

```c
ER_ID acre_cyc(T_CCYC* pk_ccyc);
```

**Overview:** Creates a cyclic handler with an automatically assigned cyclic handler ID.

**Arguments:**
- `pk_ccyc` -- Pointer to the cyclic handler creation packet

**Return value:** `ER_ID` -- The created cyclic handler ID, or an error code

**Processing:** Calls `syscall(-TFN_ACRE_CYC, pk_ccyc)`.

---

#### del_cyc

```c
ER del_cyc(ID cycid);
```

**Overview:** Deletes a cyclic handler.

**Arguments:**
- `cycid` -- Cyclic handler ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEL_CYC, cycid)`.

---

#### sta_cyc

```c
ER sta_cyc(ID cycid);
```

**Overview:** Starts the operation of a cyclic handler.

**Arguments:**
- `cycid` -- Cyclic handler ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_STA_CYC, cycid)`.

---

#### stp_cyc

```c
ER stp_cyc(ID cycid);
```

**Overview:** Stops the operation of a cyclic handler.

**Arguments:**
- `cycid` -- Cyclic handler ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_STP_CYC, cycid)`.

---

#### ref_cyc

```c
ER ref_cyc(ID cycid, T_RCYC* pk_rcyc);
```

**Overview:** References the state of a cyclic handler.

**Arguments:**
- `cycid` -- Cyclic handler ID
- `pk_rcyc` -- Pointer to where the cyclic handler state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_CYC, cycid, pk_rcyc)`.

---

### Alarm Handlers (6 functions)

#### cre_alm

```c
ER cre_alm(ID almid, T_CALM* pk_calm);
```

**Overview:** Creates an alarm handler.

**Arguments:**
- `almid` -- Alarm handler ID
- `pk_calm` -- Pointer to the alarm handler creation packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_CRE_ALM, almid, pk_calm)`.

---

#### acre_alm

```c
ER_ID acre_alm(T_CALM* pk_calm);
```

**Overview:** Creates an alarm handler with an automatically assigned alarm handler ID.

**Arguments:**
- `pk_calm` -- Pointer to the alarm handler creation packet

**Return value:** `ER_ID` -- The created alarm handler ID, or an error code

**Processing:** Calls `syscall(-TFN_ACRE_ALM, pk_calm)`.

---

#### del_alm

```c
ER del_alm(ID almid);
```

**Overview:** Deletes an alarm handler.

**Arguments:**
- `almid` -- Alarm handler ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEL_ALM, almid)`.

---

#### sta_alm

```c
ER sta_alm(ID almid, RELTIM almtim);
```

**Overview:** Starts the operation of an alarm handler.

**Arguments:**
- `almid` -- Alarm handler ID
- `almtim` -- Relative time until the alarm is activated

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_STA_ALM, almid, almtim)`.

---

#### stp_alm

```c
ER stp_alm(ID almid);
```

**Overview:** Stops the operation of an alarm handler.

**Arguments:**
- `almid` -- Alarm handler ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_STP_ALM, almid)`.

---

#### ref_alm

```c
ER ref_alm(ID almid, T_RALM* pk_ralm);
```

**Overview:** References the state of an alarm handler.

**Arguments:**
- `almid` -- Alarm handler ID
- `pk_ralm` -- Pointer to where the alarm handler state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_ALM, almid, pk_ralm)`.

---

### Overrun Handlers (4 functions)

#### def_ovr

```c
ER def_ovr(T_DOVR* pk_dovr);
```

**Overview:** Defines an overrun handler.

**Arguments:**
- `pk_dovr` -- Pointer to the overrun handler definition packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEF_OVR, pk_dovr)`.

---

#### sta_ovr

```c
ER sta_ovr(ID tskid, OVRTIM ovrtim);
```

**Overview:** Starts the operation of the overrun handler.

**Arguments:**
- `tskid` -- Target task ID
- `ovrtim` -- Overrun detection time

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_STA_OVR, tskid, ovrtim)`.

---

#### stp_ovr

```c
ER stp_ovr(ID tskid);
```

**Overview:** Stops the operation of the overrun handler.

**Arguments:**
- `tskid` -- Target task ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_STP_OVR, tskid)`.

---

#### ref_ovr

```c
ER ref_ovr(ID tskid, T_ROVR* pk_rovr);
```

**Overview:** References the state of the overrun handler.

**Arguments:**
- `tskid` -- Target task ID
- `pk_rovr` -- Pointer to where the overrun handler state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_OVR, tskid, pk_rovr)`.

## Notes

- 19 functions in total.
- System time: 3 functions (set/get/isig). `isig_tim` is an empty stub.
- Cyclic handlers: 6 functions (cre/acre/del/sta/stp/ref).
- Alarm handlers: 6 functions (cre/acre/del/sta/stp/ref).
- Overrun handlers: 4 functions (def/sta/stp/ref).
- The timer tick is set to ~17ms (PIT, HZ=60) in `include/config.h` (`TIC_NUME=17`, `TIC_DENO=1000`). The APIC timer runs at an independent period.
