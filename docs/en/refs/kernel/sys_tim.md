# sys_tim.c / sys_tim.h

Target files: `kernel/sys_tim.c`, `kernel/sys_tim.h`

## Overview

System call implementation for system time management. Provides a mechanism for setting and getting the system time (`SYSTIM`), based on the Micro ITRON v4.0.0 specification.

The system time is managed by the `SYSTIM` structure, which represents a 64-bit time value with two fields: the upper 32 bits (`h`) and the lower 32 bits (`l`). It is stored in the global variable `system_time`.

### Data Structure

```c
extern SYSTIM system_time;
```

`SYSTIM` is a structure made up of upper and lower 32-bit values (`h`, `l`).

## Function Reference

### tim_init

```c
void tim_init(void)
```

**Summary:** Initializes the system time.

**Arguments:** None

**Return value:** None

**Processing:**
1. `system_time.l = 0` (sets the lower 32 bits to 0)
2. `system_time.h = 0` (sets the upper 32 bits to 0)

---

### sys_set_tim

```c
ER sys_set_tim(W apic, SYSTIM* p_systim)
```

**Summary:** Sets the system time.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID (calling CPU) |
| p_systim | SYSTIM* | Time value to set |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |

**Processing:**
1. Copy `p_systim->l` into `system_time.l`
2. Copy `p_systim->h` into `system_time.h`
3. Return E_OK

---

### sys_get_tim

```c
ER sys_get_tim(W apic, SYSTIM* p_systim)
```

**Summary:** Gets the current system time.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| p_systim | SYSTIM* | Destination for the time value |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |

**Processing:**
1. Copy `system_time.l` into `p_systim->l`
2. Copy `system_time.h` into `p_systim->h`
3. Return E_OK

---

### sys_isig_tim

```c
void sys_isig_tim(W apic)
```

**Summary:** System time update notification from the timer interrupt (for non-task context).

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |

**Return value:** None

**Processing:**
1. Add `TIC_NUME` (17) to `system_time.l`
2. If the lower 32 bits overflow, increment `system_time.h` by 1 (carry)

**Called from:** `timer_intr()` (`i386/timer.c`), on every CPU 0 tick.
Because timeout processing (`sched_timeout`) and the cyclic/alarm handlers (`cyc_intr`/`alm_intr`) are
called separately inside `timer_intr`, this function is responsible only for updating the system time.

## Notes

- The system time represents a 64-bit value as two 32-bit fields. The unit is milliseconds.
- The timer tick period is `TIC_NUME = 17` milliseconds (`include/config.h`). The PIT is set to HZ=60, so 1 tick ≈ 16.7ms.
- `sys_isig_tim` is called from `timer_intr()` on every CPU 0 tick. Timeout processing and the cyclic/alarm handlers are handled through a separate path inside `timer_intr`.
- In the SMP environment there is no mutual exclusion for reads and writes of `system_time`, so consistency under simultaneous access from multiple CPUs is not guaranteed. However, since `sys_isig_tim` is called only from CPU 0, write contention does not occur.
