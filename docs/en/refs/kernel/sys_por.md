# sys_por.c / sys_por.h

Target files: `kernel/sys_por.c`, `kernel/sys_por.h`

## Overview

System call implementation for the rendezvous port. Provides a pattern-matching and bidirectional message communication mechanism based on the Micro ITRON v4.0.0 specification.

A rendezvous is a client-server style synchronous communication scheme. The calling side (caller) sends a message with a calling pattern (`calptn`) to a rendezvous port, and the accepting side (acceptor/server) receives the message by specifying an accepting pattern (`acpptn`). A match is established when the bitwise AND of the patterns is non-zero. After the rendezvous is established, the calling side transitions to the waiting state (TTS_WAI) until the server's reply (`rpl_rdv`).

### Data Structure

```c
typedef struct t_por {
    T_LINK    wlink_c;    /* queue of tasks waiting to call (caller) */
    T_LINK    wlink_a;    /* queue of tasks waiting to accept (acceptor) */
    ATR       poratr;     /* port attribute (TA_TFIFO/TA_TPRI) */
    UINT      maxcmsz;    /* maximum call message size */
    UINT      maxrmsz;    /* maximum reply message size */
    UINT      rdvno;      /* rendezvous number counter (upper 16 bits) */
    STAT      act;        /* created flag */
} T_POR;
```

Relevant fields of the task structure:
- `tsk[].acpptn`: accepting pattern
- `tsk[].calptn`: calling pattern
- `tsk[].por_msg`: message buffer pointer
- `tsk[].por_msgsz`: message size
- `tsk[].p_rdvno`: pointer to the destination for the rendezvous number
- `tsk[].rdvno`: rendezvous number

Composition of the rendezvous number (`RDVNO`):
- Upper 16 bits: the port's `rdvno` counter (incremented on each creation)
- Lower 16 bits: the task ID of the calling task

### Constants

- `MAX_PORID`: 16 (`include/config.h`)
- `TBIT_RDVPTN`: 32 bits (`include/config.h`)

## Function Reference

### por_init

```c
void por_init(void)
```

**Summary:** Initializes all rendezvous ports.

**Arguments:** None

**Return value:** None

**Processing:**
1. Loop over all entries from ID 1 to `MAX_PORID`
2. Initialize the call wait queue (`wlink_c`) and the accept wait queue (`wlink_a`) as empty lists
3. Set `act = 0`

---

### sys_cre_por

```c
ER sys_cre_por(W apic, ID porid, T_CPOR* pk_cpor)
```

**Summary:** Creates a rendezvous port with the specified ID.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| porid | ID | Port ID (1 ~ MAX_PORID) |
| pk_cpor | T_CPOR* | Creation information packet (poratr, maxcmsz, maxrmsz) |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_OBJ | Already created |

**Processing:**
1. ID range and existence check
2. Copy `poratr`, `maxcmsz`, `maxrmsz` from `pk_cpor`
3. Initialize `rdvno` to 0
4. Creation completes with `act = 1`

---

### sys_acre_por

```c
ER_ID sys_acre_por(W apic, T_CPOR* pk_cpor)
```

**Summary:** Creates a rendezvous port with an automatically assigned ID.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| pk_cpor | T_CPOR* | Creation information packet |

**Return value:** Undefined (not implemented)

**Processing:** Not implemented. The function body is empty.

---

### sys_del_por

```c
ER sys_del_por(W apic, ID porid)
```

**Summary:** Deletes a rendezvous port. Waiting tasks are notified with E_DLT.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| porid | ID | Port ID |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. Notify all tasks in the call wait queue (`wlink_c`) with E_DLT and change them to `TTS_RDY`
3. Apply the same processing to all tasks in the accept wait queue (`wlink_a`)
4. Reset both queues to empty lists
5. Deletion completes with `act = 0`

---

### sys_cal_por

```c
ER_UINT sys_cal_por(W apic, ID porid, RDVPTN calptn, VP msg, UINT cmsgsz)
```

**Summary:** Calls a rendezvous (waits forever).

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| porid | ID | Port ID |
| calptn | RDVPTN | Calling pattern (bit pattern) |
| msg | VP | Message buffer (used for both sending and receiving) |
| cmsgsz | UINT | Call message size |

**Return value:** The return value of `sys_tcal_por` (on success: reply message size)

**Processing:** Delegates to `sys_tcal_por` with `TMO_FEVR` and `rdvno = 0` specified.

---

### sys_tcal_por

```c
ER_UINT sys_tcal_por(W apic, ID porid, RDVPTN calptn, VP msg, UINT cmsgsz, TMO tmout, RDVNO rdvno)
```

**Summary:** Calls a rendezvous with a timeout.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| porid | ID | Port ID |
| calptn | RDVPTN | Calling pattern |
| msg | VP | Message buffer |
| cmsgsz | UINT | Message size |
| tmout | TMO | Timeout |
| rdvno | RDVNO | Rendezvous number when forwarding (0 means generate a new one) |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Rendezvous established (transitions to waiting for reply) |
| E_ID | ID out of range |
| E_NOEXS | Object not created |
| E_TMOUT | Timeout |

**Processing:**
1. ID and existence check
2. If a task waiting to accept exists and the patterns match (`calptn & t->acpptn != 0`):
   - Change the calling task to `TTS_WAI` and remove it from the scheduler queue
   - Change the accepting task to `TTS_RDY`
   - Copy the message into the accepting task's buffer
   - Set the message size as the return value
   - Generate and set the rendezvous number (upper 16 bits: counter, lower 16 bits: calling task ID)
   - Increment the `rdvno` counter
   - Insert the accepting task into the scheduler queue
   - Request a task switch with `sched_next_tsk`
3. If the patterns do not match or the queue is empty:
   - If `TMO_POL`, return E_TMOUT
   - Insert into the call wait queue (FIFO order with `TA_TFIFO`, priority order with `TA_TPRI`)
   - Save the task's `calptn`, `por_msg`, `por_msgsz`, `rdvno`
   - Block with `sys_slp_tsk` / `sys_tslp_tsk`

---

### sys_acp_por

```c
ER_UINT sys_acp_por(W apic, ID porid, RDVPTN acpptn, RDVNO* p_rdvno, VP msg)
```

**Summary:** Accepts a rendezvous (waits forever).

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| porid | ID | Port ID |
| acpptn | RDVPTN | Accepting pattern |
| p_rdvno | RDVNO* | Destination for the rendezvous number |
| msg | VP | Receive message buffer |

**Return value:** The return value of `sys_tacp_por` (on success: message size)

**Processing:** Delegates to `sys_tacp_por` with `TMO_FEVR` specified.

---

### sys_pacp_por

```c
ER_UINT sys_pacp_por(W apic, ID porid, RDVPTN acpptn, RDVNO* p_rdvno, VP msg)
```

**Summary:** Accepts a rendezvous by polling.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| porid | ID | Port ID |
| acpptn | RDVPTN | Accepting pattern |
| p_rdvno | RDVNO* | Destination for the rendezvous number |
| msg | VP | Receive message buffer |

**Return value:** Undefined (not implemented)

**Processing:** Not implemented. The function body is empty.

---

### sys_tacp_por

```c
ER_UINT sys_tacp_por(W apic, ID porid, RDVPTN acpptn, RDVNO* p_rdvno, VP msg, UINT cmsgsz, TMO tmout)
```

**Summary:** Accepts a rendezvous with a timeout.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| porid | ID | Port ID |
| acpptn | RDVPTN | Accepting pattern |
| p_rdvno | RDVNO* | Destination for the rendezvous number |
| msg | VP | Receive message buffer |
| cmsgsz | UINT | Message size |
| tmout | TMO | Timeout |

**Return value:**
| Value | Description |
|------|------|
| Positive value | Message size (rendezvous established) |
| E_OK | Return after waiting |
| E_ID | ID out of range |
| E_NOEXS | Object not created |
| E_TMOUT | Timeout |

**Processing:**
1. ID and existence check
2. If a task waiting to call exists and the patterns match (`acpptn & t->calptn != 0`):
   - Remove the calling task from the wait queue
   - Copy the message into the accepting task's buffer
   - Set the rendezvous number (use the calling task's `rdvno` if it has one; otherwise generate a new one)
   - Increment the `rdvno` counter
   - Return the message size
3. If there is no match:
   - If `TMO_POL`, return E_TMOUT
   - Insert into the accept wait queue
   - Save the task's `acpptn`, `por_msg`, `p_rdvno`
   - Block with `sys_slp_tsk` / `sys_tslp_tsk`

---

### sys_fwd_por

```c
ER sys_fwd_por(W apic, ID porid, RDVPTN calptn, RDVNO rdvno, VP msg, UINT cmsgsz)
```

**Summary:** Forwards a rendezvous to another port.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| porid | ID | Destination port ID |
| calptn | RDVPTN | Calling pattern |
| rdvno | RDVNO | Original rendezvous number |
| msg | VP | Message buffer |
| cmsgsz | UINT | Message size |

**Return value:** The return value of `sys_tcal_por`

**Processing:** Calls `sys_tcal_por`, passing the original rendezvous number (`rdvno`). This carries over the rendezvous number so that the original calling task can receive the reply.

---

### sys_rpl_rdv

```c
ER sys_rpl_rdv(W apic, RDVNO rdvno, VP msg, UINT rmsgsz)
```

**Summary:** Replies to a rendezvous (the server side returns a response to the caller).

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| rdvno | RDVNO | Rendezvous number |
| msg | VP | Reply message |
| rmsgsz | UINT | Reply message size |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_OBJ | The task is not in the rendezvous waiting state, or the rendezvous number does not match |

**Processing:**
1. Extract the task ID from the lower 16 bits of the rendezvous number
2. Check that the task is in the `TTS_WAI` state and that the rendezvous number matches (E_OBJ if not)
3. Copy the reply message into the calling task's buffer
4. Set the reply message size into the return value register
5. Insert the calling task into the scheduler queue (return it to runnable)

**Caveat:** The condition `!(tsk[tskid].tskstat == TTS_WAI) && (tsk[tskid].rdvno == rdvno)` logically evaluates as `tskstat != TTS_WAI && rdvno == rdvno`, so it may differ from the intent (`||` would be correct).

---

### sys_ref_por

```c
ER sys_ref_por(W apic, ID porid, T_RPOR* pk_rpor)
```

**Summary:** References the state of a rendezvous port.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| porid | ID | Port ID |
| pk_rpor | T_RPOR* | Destination for the reference information |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. Set the task waiting to call (`ctskid`) (`TSK_NONE` if none)
3. Set the task waiting to accept (`atskid`) (`TSK_NONE` if none)

---

### sys_ref_rdv

```c
ER sys_ref_rdv(W apic, RDVNO rdvno, T_RRDV* pk_rrdv)
```

**Summary:** References the state of a rendezvous.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| rdvno | RDVNO | Rendezvous number |
| pk_rrdv | T_RRDV* | Destination for the reference information |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_OBJ | The rendezvous does not exist |

**Processing:**
1. Extract the task ID from the rendezvous number
2. Check consistency between the task state and the rendezvous number
3. Set the lower 16 bits of the rendezvous number (the task ID) into `wtskid`

## Notes

- Rendezvous communication consists of the following 3 stages:
  1. **Call** (`cal_por`): the client sends a message and waits for the rendezvous to be established
  2. **Accept** (`acp_por`): the server receives the message and does the processing
  3. **Reply** (`rpl_rdv`): the server returns the result, and the client resumes
- Pattern matching: a match is established when `calptn & acpptn != 0`. This allows a server to accept only specific kinds of requests.
- `sys_fwd_por` enables multi-stage rendezvous. Even if an intermediate server forwards to another port, the original calling task receives the final reply.
- `sys_acre_por` and `sys_pacp_por` are not implemented.
- In the header file (`sys_por.h`), the signatures of `sys_tcal_por` and `sys_tacp_por` differ from the implementation (the position of the TMO argument is different).
