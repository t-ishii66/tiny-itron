# sys_mbf.c / sys_mbf.h

Target files: `kernel/sys_mbf.c`, `kernel/sys_mbf.h`

## Overview

System call implementation of message buffers. Provides a circular buffer mechanism for variable-length messages based on the Micro ITRON v4.0.0 specification.

Unlike mailboxes, a message buffer copies the message body into a kernel-managed ring buffer. This allows the sender to reuse its buffer after sending a message. Each message consists of a size prefix (`unsigned long`, 4 bytes) and the message body, and is aligned to a 4-byte boundary.

### Data Structure

```c
typedef struct t_mbf {
    T_LINK         wlink_r;         /* receive-wait task queue */
    T_LINK         wlink_s;         /* send-wait task queue */
    T_TSK*         wtsk;            /* (unused) */
    ATR            mbfatr;          /* message buffer attribute */
    UINT           maxmsz;          /* maximum message size */
    SIZE           mbfsz;           /* size of the whole buffer */
    VP             mbf;             /* buffer start pointer */
    UINT           smsgcnt;         /* number of stored messages */
    unsigned char* mbf_end;         /* buffer end pointer */
    unsigned char* mbf_r;           /* read pointer */
    unsigned char* mbf_w;           /* write pointer */
    VP             mbf_alloc_base;  /* original pointer when dynamically allocated */
    STAT           mbf_alloc;       /* whether the kernel allocated it dynamically */
    STAT           act;             /* created flag */
} T_MBF;
```

Ring buffer layout:
```
[size(4B)][message data...][size(4B)][message data...]...
 ^mbf_r                     ^mbf_w                        ^mbf_end
```

### Constants

- `MAX_MBFID`: 16 (`include/config.h`)

## Function Reference

### mbf_init

```c
void mbf_init(void)
```

**Overview:** Initializes all message buffers.

**Arguments:** None

**Return value:** None

**Processing:**
1. Loop over all entries from ID 1 to `MAX_MBFID`
2. Initialize each entry's send-wait queue (`wlink_s`) and receive-wait queue (`wlink_r`) to empty lists
3. Set `act = 0`

---

### sys_cre_mbf

```c
ER sys_cre_mbf(W apic, ID mbfid, T_CMBF* pk_cmbf)
```

**Overview:** Creates a message buffer with the specified ID.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mbfid | ID | Message buffer ID (1 ~ MAX_MBFID) |
| pk_cmbf | T_CMBF* | Creation information packet (mbfatr, maxmsz, mbfsz, mbf) |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_OBJ | Already created |

**Processing:**
1. ID range and existence check
2. Copy `mbfatr`, `maxmsz`, `mbfsz`, `mbf` from `pk_cmbf`
3. If `mbf` is NULL, allocate dynamically with `kmem_alloc` (Supervisor page, `mbf_alloc = 1`)
4. Align the buffer start address up to a 4-byte boundary
5. Align the buffer end address down to a 4-byte boundary
6. Set the aligned end address in `mbf_end`
7. Creation completes with `act = 1`, `smsgcnt = 0`

**Note:** `mbf_r` and `mbf_w` are explicitly initialized to the buffer start address (the aligned `mbf`).

---

### sys_acre_mbf

```c
ER_ID sys_acre_mbf(W apic, T_CMBF* pk_cmbf)
```

**Overview:** Creates a message buffer with an automatically assigned ID.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| pk_cmbf | T_CMBF* | Creation information packet |

**Return value:** The assigned ID (positive value) or an error code (`E_NOID`: none free)

**Processing:**
1. Scan from `mbf[1]` to `mbf[MAX_MBFID]` looking for an unused entry with `act == 0`
2. If one is found, delegate creation to `sys_cre_mbf(apic, i, pk_cmbf)`
3. On success, return the assigned ID
4. If no free entry is found, return `E_NOID`

---

### sys_del_mbf

```c
ER sys_del_mbf(W apic, ID mbfid)
```

**Overview:** Deletes a message buffer. Waiting tasks are notified with E_DLT.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mbfid | ID | Message buffer ID |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. Notify all tasks in the send-wait queue (`wlink_s`) with E_DLT, change them to `TTS_RDY`, and insert them into the scheduler queue
3. Do the same for all tasks in the receive-wait queue (`wlink_r`)
4. Free the dynamically allocated buffer (`mbf_alloc_base`) with `kmem_free` (Supervisor page)
5. Reset both queues to empty lists, `act = 0`

---

### sys_snd_mbf

```c
ER sys_snd_mbf(W apic, ID mbfid, VP msg, UINT msgsz)
```

**Overview:** Sends a message to a message buffer (waits forever).

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mbfid | ID | Message buffer ID |
| msg | VP | Message data pointer |
| msgsz | UINT | Message size (bytes) |

**Return value:** The return value of `sys_tsnd_mbf(apic, mbfid, msg, msgsz, TMO_FEVR)`

**Processing:** Delegates to `sys_tsnd_mbf` specifying `TMO_FEVR`.

---

### sys_psnd_mbf

```c
ER sys_psnd_mbf(W apic, ID mbfid, VP msg, UINT msgsz)
```

**Overview:** Sends a message to a message buffer by polling.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mbfid | ID | Message buffer ID |
| msg | VP | Message data pointer |
| msgsz | UINT | Message size |

**Return value:** Same as the return value of `sys_tsnd_mbf`.

**Processing:** Delegates to `sys_tsnd_mbf(apic, mbfid, msg, msgsz, TMO_POL)`.

---

### sys_tsnd_mbf

```c
ER sys_tsnd_mbf(W apic, ID mbfid, VP msg, UINT msgsz, TMO tmout)
```

**Overview:** Sends a message to a message buffer with a timeout.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mbfid | ID | Message buffer ID |
| msg | VP | Message data pointer |
| msgsz | UINT | Message size |
| tmout | TMO | Timeout |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |
| E_TMOUT | Timeout |

**Processing:**
1. ID and existence check
2. If a receive-waiting task exists:
   - Copy the message data directly into the receiving task's buffer (`bcopy`)
   - Set the message size with `proc_set_return_value()`
   - Remove the tlink from the timeout queue with `sched_timeout_rem_if_exist()`
   - Remove it from the wait queue, change it to `TTS_RDY`, and insert it into the scheduler queue
   - Return E_OK
3. If there is no receive-waiting task:
   - If `TMO_POL`, return E_TMOUT
   - Insert the task into the send-wait queue (FIFO order with `TA_TFIFO`, otherwise priority order)
   - If the message of the first send-waiting task fits in the buffer, store it with `mbf_put` and remove it from the wait queue
   - If it does not fit, block with `sys_slp_tsk` / `sys_tslp_tsk`

---

### sys_rcv_mbf

```c
ER_UINT sys_rcv_mbf(W apic, ID mbfid, VP msg)
```

**Overview:** Receives a message from a message buffer (waits forever).

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mbfid | ID | Message buffer ID |
| msg | VP | Receive buffer pointer |

**Return value:** The return value of `sys_trcv_mbf(apic, mbfid, msg, TMO_FEVR)` (on success: message size)

**Processing:** Delegates to `sys_trcv_mbf` specifying `TMO_FEVR`.

---

### sys_prcv_mbf

```c
ER_UINT sys_prcv_mbf(W apic, ID mbfid, VP msg)
```

**Overview:** Receives a message from a message buffer by polling.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mbfid | ID | Message buffer ID |
| msg | VP | Receive buffer pointer |

**Return value:** Same as the return value of `sys_trcv_mbf` (on success: message size, on failure: `E_TMOUT`).

**Processing:** Delegates to `sys_trcv_mbf(apic, mbfid, msg, TMO_POL)`.

---

### sys_trcv_mbf

```c
ER_UINT sys_trcv_mbf(W apic, ID mbfid, VP msg, TMO tmout)
```

**Overview:** Receives a message from a message buffer with a timeout.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mbfid | ID | Message buffer ID |
| msg | VP | Receive buffer pointer |
| tmout | TMO | Timeout |

**Return value:**
| Value | Description |
|------|------|
| Positive value | Message size (normal completion) |
| E_OK | Return after a timeout wait |
| E_ID | ID out of range |
| E_NOEXS | Object not created |
| E_TMOUT | Timeout |

**Processing:**
1. ID and existence check
2. Check whether there is a message in the buffer with `mbf_check`
3. If there is a message:
   - Take it out of the ring buffer with `mbf_get` and copy it to `msg`
   - Re-evaluate send-waiting tasks with `mbf_snd_check`
   - Return the message size
4. If there is no message:
   - If `TMO_POL`, return E_TMOUT
   - Insert the task into the receive-wait queue
   - Block with `sys_slp_tsk` / `sys_tslp_tsk`

---

### sys_ref_mbf

```c
ER sys_ref_mbf(W apic, ID mbfid, T_RMBF* pk_rmbf)
```

**Overview:** References the state of a message buffer.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mbfid | ID | Message buffer ID |
| pk_rmbf | T_RMBF* | Where to store the reference information |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. Set the send-waiting task (`stskid`) and the receive-waiting task (`rtskid`) (`TSK_NONE` if none)
3. Set the number of stored messages (`smsgcnt`) and the free space (`fmbfsz`)

---

### mbf_snd_check

```c
void mbf_snd_check(ID mbfid)
```

**Overview:** Re-evaluates the tasks in the send-wait queue and stores their messages if there is free space in the buffer.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| mbfid | ID | Message buffer ID |

**Return value:** None

**Processing:**
1. Scan the send-wait queue in order from the head
2. If the buffer's free space (`mbf_rest`) is at least the task's message size:
   - Store the message in the buffer with `mbf_put`
   - Change the task to `TTS_RDY` and set E_OK as its return value
   - Insert it into the scheduler queue and remove it from the wait queue
3. If there is not enough free space, end the scan

---

### mbf_rest

```c
UINT mbf_rest(ID mbfid)
```

**Overview:** Calculates the free space of the ring buffer.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| mbfid | ID | Message buffer ID |

**Return value:** Free space (bytes). The value with `sizeof(unsigned long)` (the size prefix) subtracted.

**Processing:**
- `mbf_w < mbf_r`: compute `mbf_r - mbf_w`
- `mbf_w >= mbf_r`: compute `(mbf_end - mbf_w) + (mbf_r - mbf)` (accounting for wraparound)
- Subtract the size prefix (`sizeof(unsigned long)`) and return

---

### mbf_check

```c
UINT mbf_check(ID mbfid)
```

**Overview:** Checks whether a message exists in the ring buffer.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| mbfid | ID | Message buffer ID |

**Return value:** 0 = no message, 1 = message present

**Processing:** Returns 0 (empty) if `mbf_w == mbf_r`, otherwise 1.

---

### mbf_put

```c
void mbf_put(ID mbfid, VP msg, UINT msgsz)
```

**Overview:** Stores a message in the ring buffer (with a size prefix).

**Arguments:**
| Name | Type | Description |
|------|------|------|
| mbfid | ID | Message buffer ID |
| msg | VP | Message data pointer |
| msgsz | UINT | Message size |

**Return value:** None

**Processing:**
1. Write the size value (`unsigned long`) to the buffer with `mbf_do_put`
2. Write the message body to the buffer with `mbf_do_put`
3. Increment `smsgcnt`

---

### mbf_get

```c
ER_UINT mbf_get(ID mbfid, VP msg)
```

**Overview:** Takes a message out of the ring buffer.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| mbfid | ID | Message buffer ID |
| msg | VP | Receive buffer pointer |

**Return value:** Message size (bytes)

**Processing:**
1. Read the size value with `mbf_do_get`
2. Read the message body of that size with `mbf_do_get`
3. Decrement `smsgcnt`
4. Return the message size

---

### mbf_do_put

```c
void mbf_do_put(ID mbfid, VP msg, UINT msgsz)
```

**Overview:** Low-level write to the ring buffer (handles wraparound).

**Arguments:**
| Name | Type | Description |
|------|------|------|
| mbfid | ID | Message buffer ID |
| msg | VP | Pointer to the data to write |
| msgsz | UINT | Write size |

**Return value:** None

**Processing:**
1. If `mbf_w < mbf_r`: copy into the contiguous region
2. If `mbf_w >= mbf_r`:
   - If it fits in the region up to the end, copy contiguously
   - If it does not fit, copy partially up to the end, then go back to the start and copy the rest (wraparound)
3. If `mbf_w` goes past the end of the buffer, reset it to the start

**Note:** This function assumes that free space has already been checked with `mbf_rest` before it is called.

---

### mbf_do_get

```c
void mbf_do_get(ID mbfid, VP msg, UINT msgsz)
```

**Overview:** Low-level read from the ring buffer (handles wraparound).

**Arguments:**
| Name | Type | Description |
|------|------|------|
| mbfid | ID | Message buffer ID |
| msg | VP | Pointer to the destination buffer |
| msgsz | UINT | Read size |

**Return value:** None

**Processing:**
1. If `mbf_r < mbf_w`: copy from the contiguous region
2. If `mbf_r >= mbf_w`:
   - If it fits in the region up to the end, copy contiguously
   - If it does not fit, copy partially up to the end, then go back to the start and copy the rest (wraparound)
3. If `mbf_r` goes past the end of the buffer, reset it to the start

## Supplementary Notes

- Unlike mailboxes, message buffers copy the message body. The sender can freely reuse the message area after sending.
- A 4-byte size prefix is added to each message in the ring buffer. The effective buffer capacity is smaller than `mbfsz` by `sizeof(unsigned long)`.
- The buffer start and end are aligned to 4-byte boundaries. This makes it work correctly even with a `kmem_alloc` from an unaligned address.
- The `mbf_rcv_check` function is implemented, but it is not called from the current code (a spare implementation for future use).
- `sys_psnd_mbf` delegates to `sys_tsnd_mbf(TMO_POL)`, `sys_prcv_mbf` to `sys_trcv_mbf(TMO_POL)`, and `sys_acre_mbf` scans for a free ID and delegates to `sys_cre_mbf`, respectively.
- There are separate queues for send waits and receive waits (`wlink_s`, `wlink_r`). Tasks normally do not exist in both queues at the same time.
