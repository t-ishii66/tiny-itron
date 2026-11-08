# sys_alm.c / sys_alm.h

Target files: `kernel/sys_alm.c`, `kernel/sys_alm.h`

## Overview

System call implementation for the alarm handler. Provides a one-shot (single-occurrence) timer handler mechanism based on the Micro ITRON v4.0.0 specification.

An alarm handler is a function handler that is called only once after a specified relative time (`almtim`) has elapsed. Unlike the cyclic handler (`sys_cyc`), it stops automatically after being called. Every time `alm_intr` is called from the timer interrupt, the remaining time is decremented, and when it drops to 0 or below the handler is called.

### Data Structure

```c
typedef struct t_alm {
    ATR      almatr;    /* alarm handler attribute */
    VP_INT   exinf;     /* extended information (argument passed to the handler) */
    FP       almhdr;    /* handler function pointer */
    STAT     almstat;   /* operating state (TALM_STA / TALM_STP) */
    RELTIM   almtim;    /* remaining time (countdown) */
    STAT     act;       /* created flag */
} T_ALM;
```

### Constants

- `MAX_ALMID`: 16 (`include/config.h`)
- `TALM_STA`: operating (counting down)
- `TALM_STP`: stopped

## Function Reference

### alm_init

```c
void alm_init(void)
```

**Summary:** Initializes all alarm handlers.

**Arguments:** None

**Return value:** None

**Processing:**
1. Loop from ID 1 to `MAX_ALMID - 1` (the loop condition is `i < MAX_ALMID`)
2. Set `act = 0` (not created)

---

### sys_cre_alm

```c
ER sys_cre_alm(W apic, ID almid, T_CALM* pk_calm)
```

**Summary:** Creates an alarm handler with the specified ID.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| almid | ID | Alarm handler ID (1 ~ MAX_ALMID) |
| pk_calm | T_CALM* | Creation information packet (almatr, exinf, almhdr) |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_OBJ | Already created |

**Processing:**
1. ID range and existence check
2. Copy `almatr`, `exinf`, `almhdr` from `pk_calm`
3. Set `almstat = TALM_STP` (stopped state)
4. Creation completes with `act = 1`

---

### sys_acre_alm

```c
ER_ID sys_acre_alm(W apic, T_CALM* pk_calm)
```

**Summary:** Creates an alarm handler with an automatically assigned ID.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| pk_calm | T_CALM* | Creation information packet |

**Return value:** Undefined (not implemented)

**Processing:** Not implemented. The function body is empty.

---

### sys_del_alm

```c
ER sys_del_alm(W apic, ID almid)
```

**Summary:** Deletes an alarm handler.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| almid | ID | Alarm handler ID |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. Deletion completes with `act = 0`

---

### sys_sta_alm

```c
ER sys_sta_alm(W apic, ID almid, RELTIM almtim)
```

**Summary:** Starts an alarm handler. The handler is called after the specified time.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| almid | ID | Alarm handler ID |
| almtim | RELTIM | Relative time until activation (number of ticks) |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. Set the specified value into the `almtim` field
3. Set `almstat = TALM_STA` (operating)

**Caveat:** If `sta_alm` is called again on an alarm that is already operating, the remaining time is overwritten and reset.

---

### sys_stp_alm

```c
ER sys_stp_alm(W apic, ID almid)
```

**Summary:** Stops an alarm handler.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| almid | ID | Alarm handler ID |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. Set `almstat = TALM_STP` (stopped)

---

### sys_ref_alm

```c
ER sys_ref_alm(W apic, ID almid, T_RALM* pk_ralm)
```

**Summary:** References the state of an alarm handler.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| almid | ID | Alarm handler ID |
| pk_ralm | T_RALM* | Destination for the reference information |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. Set the current operating state into `almstat`
3. Set the remaining time (`almtim`) into `lefttim`

---

### alm_intr

```c
void alm_intr(unsigned long delta)
```

**Summary:** Called from the timer interrupt handler; performs the countdown processing for all alarm handlers.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| delta | unsigned long | Elapsed time (number of ticks) |

**Return value:** None (the implementation contains `return E_OK`, but the return type is `void`)

**Processing:**
1. Scan from ID 1 to `MAX_ALMID - 1` (the loop condition is `i < MAX_ALMID`)
2. Process only entries that have been created (`act != 0`):
   - If `almtim` is greater than 0: subtract `delta` from `almtim`
   - If after the subtraction `almtim` is less than 0 and `almstat` is `TALM_STA`:
     - Call the handler function: `(*alm[i].almhdr)(alm[i].exinf)`

**Caveat:** Because there is no processing that changes `almstat` to `TALM_STP` after the handler is called, the handler may be called again on the next `alm_intr` call (because `almtim` remains negative). To correctly achieve one-shot behavior, `almstat = TALM_STP` must be set after the handler is called.

## Notes

- Alarm handlers run in a non-task context (inside the timer interrupt handler). Blocking system calls cannot be used within the handler.
- Difference from the cyclic handler (`sys_cyc`): the alarm handler is one-shot, and once the handler has been called, that's the end of it. The cyclic handler automatically resets its period and repeats.
- Because the scan range of `alm_intr` is `i < MAX_ALMID`, the alarm handler with ID = MAX_ALMID is not processed.
- Even though the return type of `alm_intr` is `void`, `return E_OK` is written, which may produce a compiler warning.
- `sys_acre_alm` is not implemented.
