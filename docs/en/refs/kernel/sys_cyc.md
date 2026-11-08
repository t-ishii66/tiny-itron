# sys_cyc.c / sys_cyc.h

Target files: `kernel/sys_cyc.c`, `kernel/sys_cyc.h`

## Overview

System call implementation for the cyclic handler. Provides a periodic handler invocation mechanism based on the Micro ITRON v4.0.0 specification.

A cyclic handler is a function handler that is called repeatedly at a specified period (`cyctim`). By setting an initial phase (`cycphs`), the timing at which activation begins can be shifted. Every time `cyc_intr` is called from the timer interrupt, the remaining time is decremented, and when it drops to 0 or below, the handler is called and the period is reset.

### Data Structure

```c
typedef struct t_cyc {
    ATR      cycatr;    /* cyclic handler attribute (TA_STA etc.) */
    VP_INT   exinf;     /* extended information (argument passed to the handler) */
    FP       cychdr;    /* handler function pointer */
    RELTIM   cyctim;    /* current remaining time (countdown) */
    RELTIM   icyctim;   /* initial period (reset value) */
    RELTIM   cycphs;    /* phase (initial delay) */
    STAT     act;       /* created flag */
    STAT     stat;      /* operating state (TCYC_STA / TCYC_STP) */
} T_CYC;
```

### Constants

- `MAX_CYCID`: 16 (`include/config.h`)
- `TCYC_STA`: operating
- `TCYC_STP`: stopped
- `TA_STA`: cyclic handler attribute (resets the period on start)

## Function Reference

### cyc_init

```c
void cyc_init(void)
```

**Summary:** Initializes all cyclic handlers.

**Arguments:** None

**Return value:** None

**Processing:**
1. Loop over all entries from ID 1 to `MAX_CYCID`
2. Set `act = 0` (not created)

---

### sys_cre_cyc

```c
ER sys_cre_cyc(W apic, ID cycid, T_CCYC* pk_ccyc)
```

**Summary:** Creates a cyclic handler with the specified ID.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| cycid | ID | Cyclic handler ID (1 ~ MAX_CYCID) |
| pk_ccyc | T_CCYC* | Creation information packet (cycatr, exinf, cychdr, cyctim, cycphs) |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_OBJ | Already created |
| E_PAR | Parameter error (cyctim == 0) |

**Processing:**
1. ID range and existence check
2. If `cyctim` is 0, return E_PAR
3. Copy `cycatr`, `exinf`, `cychdr`, `cyctim`, `cycphs` from `pk_ccyc`
4. Save the value of `cyctim` into `icyctim` (the initial value for resetting)
5. Completes with `act = 1`, `stat = TCYC_STP` (stopped state right after creation)

---

### sys_acre_cyc

```c
ER_ID sys_acre_cyc(W apic, T_CCYC* pk_ccyc)
```

**Summary:** Creates a cyclic handler with an automatically assigned ID.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| pk_ccyc | T_CCYC* | Creation information packet |

**Return value:** Undefined (not implemented)

**Processing:** Not implemented. The function body is empty.

---

### sys_del_cyc

```c
ER sys_del_cyc(W apic, ID cycid)
```

**Summary:** Deletes a cyclic handler.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| cycid | ID | Cyclic handler ID |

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

### sys_sta_cyc

```c
ER sys_sta_cyc(W apic, ID cycid)
```

**Summary:** Starts a cyclic handler.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| cycid | ID | Cyclic handler ID |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. Set `stat = TCYC_STA` (operating)
3. If the `TA_STA` attribute is set:
   - Reset `cyctim` to `icyctim` (initial period)
   - Reset `cycphs` to 0

---

### sys_stp_cyc

```c
ER sys_stp_cyc(W apic, ID cycid)
```

**Summary:** Stops a cyclic handler.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| cycid | ID | Cyclic handler ID |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. Set `stat = TCYC_STP` (stopped)

---

### sys_ref_cyc

```c
ER sys_ref_cyc(W apic, ID cycid, T_RCYC* pk_rcyc)
```

**Summary:** References the state of a cyclic handler.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| cycid | ID | Cyclic handler ID |
| pk_rcyc | T_RCYC* | Destination for the reference information |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. Set the current operating state (`stat`) into `cycstat`
3. Set the remaining time until the next activation (`cycphs + cyctim`) into `lefttim`

---

### cyc_intr

```c
void cyc_intr(unsigned long delta)
```

**Summary:** Called from the timer interrupt handler; performs the countdown processing for all cyclic handlers.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| delta | unsigned long | Elapsed time (number of ticks) |

**Return value:** None

**Processing:**
1. Scan from ID 1 to `MAX_CYCID - 1` (the loop condition is `i < MAX_CYCID`)
2. Process only entries that have been created (`act != 0`):
   - If the phase (`cycphs`) is greater than 0: subtract `delta` from `cycphs` (during the initial delay)
   - If the phase is 0 or below: subtract `delta` from `cyctim`
   - If `cyctim` becomes less than 0:
     - Reset `cyctim` to `icyctim` (initial period)
     - If `stat` is `TCYC_STA` (operating), call the handler function: `(*cyc[i].cychdr)(cyc[i].exinf)`

## Notes

- Cyclic handlers run in a non-task context (inside the timer interrupt handler). Therefore, blocking system calls cannot be used within the handler.
- Because `cyc_intr` scans all created cyclic handlers, the countdown of `cyctim` is performed even when `stat == TCYC_STP`. However, the handler call is executed only in the `TCYC_STA` case.
- The phase (`cycphs`) is effective only the first time. On reset, `cycphs` is not touched, and only `cyctim` is reset to `icyctim`. However, when `sys_sta_cyc` is called with the `TA_STA` attribute, it is reset to `cycphs = 0`.
- Because the scan range of `cyc_intr` is `i < MAX_CYCID` (less than MAX_CYCID), the cyclic handler with ID = MAX_CYCID is not processed.
- `sys_acre_cyc` is not implemented.
