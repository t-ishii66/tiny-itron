# sys_mbx.c / sys_mbx.h

Target files: `kernel/sys_mbx.c`, `kernel/sys_mbx.h`

## Overview

System call implementation for the mailbox. Provides a prioritized message queue mechanism based on the Micro ITRON v4.0.0 specification.

A mailbox is a synchronization and communication object for passing message pointers between tasks. Messages are stored as linked lists in per-priority queues (the `mprihd` array), and on reception the first message is taken from the highest-priority queue.

### Data Structure

```c
typedef struct t_mbx {
    T_LINK    wlink;       /* queue of tasks waiting to receive */
    ATR       mbxatr;      /* mailbox attribute (TA_MFIFO/TA_MPRI, TA_TFIFO/TA_TPRI) */
    PRI       maxmpri;     /* maximum message priority */
    VP        mprihd;      /* per-priority message header array */
    STAT      mbx_alloc;   /* whether the kernel dynamically allocated mprihd */
    STAT      act;         /* created flag */
} T_MBX;
```

Message storage scheme: `mprihd[pri]` is the head pointer of the message linked list for each priority. Messages are linked through `T_MSG` (effectively a pointer), and the tail is terminated with NULL. With `TA_MFIFO`, all messages are stored uniformly at priority 1; with `TA_MPRI`, they are sorted by the `msgpri` field of the `T_MSG_PRI` structure.

### Constants

- `MAX_MBXID`: 16 (`include/config.h`)

## Function Reference

### mbx_init

```c
void mbx_init(void)
```

**Summary:** Initializes all mailboxes.

**Arguments:** None

**Return value:** None

**Processing:**
1. Loop over all entries from ID 1 to `MAX_MBXID`
2. Initialize each entry's wait queue (`wlink`) as an empty doubly linked list (self-referencing)
3. Set the `act` flag to 0 (not created)

---

### sys_cre_mbx

```c
ER sys_cre_mbx(W apic, ID mbxid, T_CMBX* pk_cmbx)
```

**Summary:** Creates a mailbox with the specified ID.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID (calling CPU) |
| mbxid | ID | Mailbox ID (1 ~ MAX_MBXID) |
| pk_cmbx | T_CMBX* | Creation information packet (mbxatr, maxmpri, mprihd) |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_OBJ | Already created |

**Processing:**
1. ID range check (1 ~ MAX_MBXID)
2. Existing object check
3. Copy `mbxatr`, `maxmpri`, `mprihd` from `pk_cmbx`
4. If `mprihd` is NULL, the kernel dynamically allocates it with `kmem_alloc` (Supervisor pages, `mbx_alloc = 1`)
5. Initialize the priority header array `mprihd[1..maxmpri]` to 0 (NULL)
6. Creation completes with `act = 1`

---

### sys_acre_mbx

```c
ER_ID sys_acre_mbx(W apic, T_CMBX* pk_cmbx)
```

**Summary:** Creates a mailbox with an automatically assigned ID.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| pk_cmbx | T_CMBX* | Creation information packet |

**Return value:**
| Value | Description |
|------|------|
| Positive value | Automatically assigned mailbox ID |
| E_NOID | No free ID |
| E_ID / E_OBJ | Error when delegating to `sys_cre_mbx` |

**Processing:**
1. Scan in order from ID 1 to `MAX_MBXID`, looking for a free entry with `act == 0`
2. If one is found, delegate creation to `sys_cre_mbx(apic, i, pk_cmbx)`
3. If creation succeeds, return the assigned ID. If there is no free entry, return `E_NOID`

---

### sys_del_mbx

```c
ER sys_del_mbx(W apic, ID mbxid)
```

**Summary:** Deletes a mailbox.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mbxid | ID | Mailbox ID |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. If `mbx_alloc` is 1, release `mprihd` with `kmem_free`
3. Reset the wait queue to an empty list
4. Deletion completes with `act = 0`

**Caveat:** Tasks remaining in the wait queue are notified with E_DLT via `proc_set_return_value(t->proc, E_DLT)`, changed to `TTS_RDY`, and inserted into the scheduler queue.

---

### sys_snd_mbx

```c
ER sys_snd_mbx(W apic, ID mbxid, T_MSG* pk_msg)
```

**Summary:** Sends a message to a mailbox.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mbxid | ID | Mailbox ID |
| pk_msg | T_MSG* | Message pointer |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. If a task waiting to receive exists:
   - Take out the first waiting task (`wlink2tsk`)
   - Deliver the message pointer directly (write it into `t->ppk_msg`)
   - Change the task state to `TTS_RDY` and insert it into the scheduler queue
   - Remove it from the wait queue
3. If no task is waiting to receive:
   - `TA_MFIFO`: store in the priority 1 queue with `mbx_ins`
   - `TA_MPRI`: store in the queue of the priority given by the message's `msgpri` field

---

### sys_rcv_mbx

```c
ER sys_rcv_mbx(W apic, ID mbxid, T_MSG** ppk_msg)
```

**Summary:** Receives a message from a mailbox (waits forever).

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mbxid | ID | Mailbox ID |
| ppk_msg | T_MSG** | Destination for the received message pointer |

**Return value:** The return value of `sys_trcv_mbx(apic, mbxid, ppk_msg, TMO_FEVR)`

**Processing:** Delegates to `sys_trcv_mbx` with `TMO_FEVR` (wait forever) specified.

---

### sys_prcv_mbx

```c
ER sys_prcv_mbx(W apic, ID mbxid, T_MSG** ppk_msg)
```

**Summary:** Receives a message from a mailbox by polling (no wait).

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mbxid | ID | Mailbox ID |
| ppk_msg | T_MSG** | Destination for the received message pointer |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion (message received successfully) |
| E_ID | ID out of range |
| E_NOEXS | Object not created |
| E_TMOUT | No message |

**Processing:**
1. ID and existence check
2. Scan `mprihd[1..maxmpri-1]` in priority order and take out the first message found
3. If a message is found, remove it with `mbx_rem`, set it into `*ppk_msg`, and return E_OK
4. If there is no message, return E_TMOUT

---

### sys_trcv_mbx

```c
ER sys_trcv_mbx(W apic, ID mbxid, T_MSG** ppk_msg, TMO tmout)
```

**Summary:** Receives a message from a mailbox with a timeout.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mbxid | ID | Mailbox ID |
| ppk_msg | T_MSG** | Destination for the received message pointer |
| tmout | TMO | Timeout (TMO_POL/TMO_FEVR/positive value) |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |
| E_TMOUT | Timeout (with TMO_POL) |

**Processing:**
1. ID and existence check
2. Scan `mprihd[1..maxmpri-1]` in priority order; if there is a message, obtain it immediately and return
3. If there is no message:
   - `TMO_POL`: return E_TMOUT immediately
   - Save `ppk_msg` into `tsk[].ppk_msg` (the destination to which `snd_mbx` delivers the message)
   - `TA_TFIFO`: insert into the wait queue in FIFO order
   - `TA_TPRI`: insert into the wait queue in task priority order
   - `TMO_FEVR`: block with `sys_slp_tsk` (wait forever)
   - Positive value: block with a timeout using `sys_tslp_tsk`

---

### sys_ref_mbx

```c
ER sys_ref_mbx(W apic, ID mbxid, T_RMBX* pk_rmbx)
```

**Summary:** References the state of a mailbox.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| mbxid | ID | Mailbox ID |
| pk_rmbx | T_RMBX* | Destination for the reference information |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | ID out of range |
| E_NOEXS | Object not created |

**Processing:**
1. ID and existence check
2. If a waiting task exists, set its ID into `wtskid`; otherwise `TSK_NONE`
3. Search for the highest-priority message and set it into `pk_msg` (NULL if none)

---

### mbx_ins

```c
void mbx_ins(ID mbxid, PRI pri, T_MSG* pk_msg)
```

**Summary:** Adds a message to the message queue of the specified priority.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| mbxid | ID | Mailbox ID |
| pri | PRI | Message priority |
| pk_msg | T_MSG* | Message pointer |

**Return value:** None

**Processing:**
1. If the queue of the specified priority is empty: set the message into `mprihd[pri]` and set the message's next pointer to NULL
2. If the queue is not empty: follow the linked list to the tail and add the message to the tail's next pointer. Set the message's next pointer to NULL

The message linked list uses `T_MSG` (effectively `void*`) as the pointer, and the first word of the message body serves as the pointer to the next message.

---

### mbx_rem

```c
void mbx_rem(ID mbxid, PRI pri)
```

**Summary:** Removes the first message from the message queue of the specified priority.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| mbxid | ID | Mailbox ID |
| pri | PRI | Message priority |

**Return value:** None

**Processing:**
1. If the queue of the specified priority is empty, do nothing
2. Set the first message's next pointer into `mprihd[pri]` (removing the head)

## Notes

- The kernel does not copy the message contents. The scheme passes the pointer to the memory region allocated by the sender directly to the receiver. Because the kernel uses the first `sizeof(T_MSG)` bytes (one pointer's worth) of the message for the linked list link, user data must be placed right after it.
- With the `TA_MPRI` attribute, messages are treated as `T_MSG_PRI` structures, and the priority is determined by the `msgpri` field.
- Note that the scan range of `sys_prcv_mbx` and `sys_trcv_mbx` is `i < maxmpri` (less than maxmpri), so the priority queue for `maxmpri` itself is not scanned.
- `sys_acre_mbx` automatically searches for a free ID and delegates to `sys_cre_mbx`.
