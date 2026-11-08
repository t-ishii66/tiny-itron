# lib_sem.c

Target file: `lib/lib_sem.c`

## Overview

A file that provides the user library wrappers for the ITRON APIs related to semaphores, event flags, data queues, and mailboxes. All functions call the kernel's system call handlers through `syscall()`. The sign-inverted value of the function code (TFN_xxx) defined in `itron.h` is passed as the first argument of `syscall()`.

## Function Reference

### Semaphores (9 functions)

#### cre_sem

```c
ER cre_sem(ID semid, T_CSEM* pk_csem);
```

**Overview:** Creates a semaphore.

**Arguments:**
- `semid` -- Semaphore ID
- `pk_csem` -- Pointer to the semaphore creation packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_CRE_SEM, semid, pk_csem)`.

---

#### acre_sem

```c
ER_ID acre_sem(T_CSEM* pk_csem);
```

**Overview:** Creates a semaphore with an automatically assigned semaphore ID.

**Arguments:**
- `pk_csem` -- Pointer to the semaphore creation packet

**Return value:** `ER_ID` -- The created semaphore ID, or an error code

**Processing:** Calls `syscall(-TFN_ACRE_SEM, pk_csem)`.

---

#### del_sem

```c
ER del_sem(ID semid);
```

**Overview:** Deletes a semaphore.

**Arguments:**
- `semid` -- Semaphore ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEL_SEM, semid)`.

---

#### sig_sem

```c
ER sig_sem(ID semid);
```

**Overview:** Returns a resource to a semaphore (count +1).

**Arguments:**
- `semid` -- Semaphore ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_SIG_SEM, semid)`.

---

#### isig_sem

```c
ER isig_sem(ID semid);
```

**Overview:** Semaphore resource return for interrupt context.

**Arguments:**
- `semid` -- Semaphore ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_ISIG_SEM, semid)`.

---

#### wai_sem

```c
ER wai_sem(ID semid);
```

**Overview:** Acquires a semaphore resource (wait forever).

**Arguments:**
- `semid` -- Semaphore ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_WAI_SEM, semid)`.

---

#### pol_sem

```c
ER pol_sem(ID semid);
```

**Overview:** Acquires a semaphore resource (polling, non-blocking).

**Arguments:**
- `semid` -- Semaphore ID

**Return value:** `ER` -- Error code (`E_TMOUT`: no resource)

**Processing:** Calls `syscall(-TFN_POL_SEM, semid)`.

---

#### twai_sem

```c
ER twai_sem(ID semid, TMO tmout);
```

**Overview:** Acquires a semaphore resource with a timeout.

**Arguments:**
- `semid` -- Semaphore ID
- `tmout` -- Timeout value (milliseconds)

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_TWAI_SEM, semid, tmout)`.

---

#### ref_sem

```c
ER ref_sem(ID semid, T_RSEM* pk_rsem);
```

**Overview:** References the state of a semaphore.

**Arguments:**
- `semid` -- Semaphore ID
- `pk_rsem` -- Pointer to where the semaphore state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_SEM, semid, pk_rsem)`.

---

### Event Flags (10 functions)

#### cre_flg

```c
ER cre_flg(ID flgid, T_CFLG* pk_cflg);
```

**Overview:** Creates an event flag.

**Arguments:**
- `flgid` -- Event flag ID
- `pk_cflg` -- Pointer to the event flag creation packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_CRE_FLG, flgid, pk_cflg)`.

---

#### acre_flg

```c
ER_ID acre_flg(T_CFLG* pk_cflg);
```

**Overview:** Creates an event flag with an automatically assigned event flag ID.

**Arguments:**
- `pk_cflg` -- Pointer to the event flag creation packet

**Return value:** `ER_ID` -- The created event flag ID, or an error code

**Processing:** Calls `syscall(-TFN_ACRE_FLG, pk_cflg)`.

---

#### del_flg

```c
ER del_flg(ID flgid);
```

**Overview:** Deletes an event flag.

**Arguments:**
- `flgid` -- Event flag ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEL_FLG, flgid)`.

---

#### set_flg

```c
ER set_flg(ID flgid, FLGPTN setptn);
```

**Overview:** Sets an event flag (bitwise OR).

**Arguments:**
- `flgid` -- Event flag ID
- `setptn` -- Bit pattern to set

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_SET_FLG, flgid, setptn)`.

---

#### iset_flg (stub)

```c
ER iset_flg(ID flgid, FLGPTN setptn);
```

**Overview:** Event flag set for interrupt context.

**Arguments:**
- `flgid` -- Event flag ID
- `setptn` -- Bit pattern to set

**Return value:** None (indeterminate value)

**Processing:** The function body is empty (not implemented).

---

#### clr_flg

```c
ER clr_flg(ID flgid, FLGPTN clrptn);
```

**Overview:** Clears an event flag (bitwise AND).

**Arguments:**
- `flgid` -- Event flag ID
- `clrptn` -- Clear pattern (bits that are 0 are cleared)

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_CLR_FLG, flgid, clrptn)`.

---

#### wai_flg

```c
ER wai_flg(ID flgid, FLGPTN waiptn, MODE wfmode, FLGPTN* p_flgptn);
```

**Overview:** Waits for an event flag (wait forever).

**Arguments:**
- `flgid` -- Event flag ID
- `waiptn` -- Wait bit pattern
- `wfmode` -- Wait mode (AND/OR, etc.)
- `p_flgptn` -- Where the flag pattern at the time the condition is satisfied is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_WAI_FLG, flgid, waiptn, wfmode, p_flgptn)`.

---

#### pol_flg

```c
ER pol_flg(ID flgid, FLGPTN waiptn, MODE wfmode, FLGPTN* p_flgptn);
```

**Overview:** Waits for an event flag (polling).

**Arguments:**
- `flgid` -- Event flag ID
- `waiptn` -- Wait bit pattern
- `wfmode` -- Wait mode
- `p_flgptn` -- Where the flag pattern at the time the condition is satisfied is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_POL_FLG, flgid, waiptn, wfmode, p_flgptn)`.

---

#### twai_flg

```c
ER twai_flg(ID flgid, FLGPTN waiptn, MODE wfmode, FLGPTN* p_flgptn, TMO tmout);
```

**Overview:** Waits for an event flag with a timeout.

**Arguments:**
- `flgid` -- Event flag ID
- `waiptn` -- Wait bit pattern
- `wfmode` -- Wait mode
- `p_flgptn` -- Where the flag pattern at the time the condition is satisfied is stored
- `tmout` -- Timeout value (milliseconds)

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_TWAI_FLG, flgid, waiptn, wfmode, p_flgptn, tmout)`.

---

#### ref_flg

```c
ER ref_flg(ID flgid, T_RFLG* pk_rflg);
```

**Overview:** References the state of an event flag.

**Arguments:**
- `flgid` -- Event flag ID
- `pk_rflg` -- Pointer to where the flag state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_FLG, flgid, pk_rflg)`.

---

### Data Queues (13 functions)

#### cre_dtq

```c
ER cre_dtq(ID dtqid, T_CDTQ* pk_cdtq);
```

**Overview:** Creates a data queue.

**Arguments:**
- `dtqid` -- Data queue ID
- `pk_cdtq` -- Pointer to the data queue creation packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_CRE_DTQ, dtqid, pk_cdtq)`.

---

#### acre_dtq

```c
ER_ID acre_dtq(T_CDTQ* pk_cdtq);
```

**Overview:** Creates a data queue with an automatically assigned data queue ID.

**Arguments:**
- `pk_cdtq` -- Pointer to the data queue creation packet

**Return value:** `ER_ID` -- The created data queue ID, or an error code

**Processing:** Calls `syscall(-TFN_ACRE_DTQ, pk_cdtq)`.

---

#### del_dtq

```c
ER del_dtq(ID dtqid);
```

**Overview:** Deletes a data queue.

**Arguments:**
- `dtqid` -- Data queue ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEL_DTQ, dtqid)`.

---

#### snd_dtq

```c
ER snd_dtq(ID dtqid, VP_INT data);
```

**Overview:** Sends data to a data queue (wait forever).

**Arguments:**
- `dtqid` -- Data queue ID
- `data` -- Data to send

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_SND_DTQ, dtqid, data)`.

---

#### psnd_dtq

```c
ER psnd_dtq(ID dtqid, VP_INT data);
```

**Overview:** Sends data to a data queue (polling).

**Arguments:**
- `dtqid` -- Data queue ID
- `data` -- Data to send

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_PSND_DTQ, dtqid, data)`.

---

#### ipsnd_dtq (commented out)

```c
#if 0
ER ipsnd_dtq(ID dtqid, VP_INT data);
#endif
```

**Overview:** Data queue send for interrupt context (polling).

**Processing:** Disabled with `#if 0`. The function body is empty.

---

#### tsnd_dtq

```c
ER tsnd_dtq(ID dtqid, VP_INT data, TMO tmout);
```

**Overview:** Sends data to a data queue with a timeout.

**Arguments:**
- `dtqid` -- Data queue ID
- `data` -- Data to send
- `tmout` -- Timeout value (milliseconds)

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_TSND_DTQ, dtqid, data, tmout)`.

---

#### fsnd_dtq

```c
ER fsnd_dtq(ID dtqid, VP_INT data);
```

**Overview:** Forcibly sends data to a data queue.

**Arguments:**
- `dtqid` -- Data queue ID
- `data` -- Data to send

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_FSND_DTQ, dtqid, data)`.

---

#### ifsnd_dtq (stub)

```c
ER ifsnd_dtq(ID ddtqid, VP_INT data);
```

**Overview:** Forced data queue send for interrupt context.

**Arguments:**
- `ddtqid` -- Data queue ID (the argument name has a typo: `ddtqid`)
- `data` -- Data to send

**Return value:** None (indeterminate value)

**Processing:** The function body is empty (not implemented).

---

#### rcv_dtq

```c
ER rcv_dtq(ID dtqid, VP_INT* p_data);
```

**Overview:** Receives data from a data queue (wait forever).

**Arguments:**
- `dtqid` -- Data queue ID
- `p_data` -- Pointer to where the received data is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_RCV_DTQ, dtqid, p_data)`.

---

#### prcv_dtq

```c
ER prcv_dtq(ID dtqid, VP_INT* p_data);
```

**Overview:** Receives data from a data queue (polling).

**Arguments:**
- `dtqid` -- Data queue ID
- `p_data` -- Pointer to where the received data is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_PRCV_DTQ, dtqid, p_data)`.

---

#### trcv_dtq

```c
ER trcv_dtq(ID dtqid, VP_INT* p_data, TMO tmout);
```

**Overview:** Receives data from a data queue with a timeout.

**Arguments:**
- `dtqid` -- Data queue ID
- `p_data` -- Pointer to where the received data is stored
- `tmout` -- Timeout value (milliseconds)

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_TRCV_DTQ, dtqid, p_data, tmout)`.

---

#### ref_dtq

```c
ER ref_dtq(ID dtqid, T_RDTQ* pk_rdtq);
```

**Overview:** References the state of a data queue.

**Arguments:**
- `dtqid` -- Data queue ID
- `pk_rdtq` -- Pointer to where the data queue state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_DTQ, dtqid, pk_rdtq)`.

---

### Mailboxes (7 functions)

#### cre_mbx

```c
ER cre_mbx(ID mbxid, T_CMBX* pk_cmbx);
```

**Overview:** Creates a mailbox.

**Arguments:**
- `mbxid` -- Mailbox ID
- `pk_cmbx` -- Pointer to the mailbox creation packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_CRE_MBX, mbxid, pk_cmbx)`.

---

#### acre_mbx

```c
ER_ID acre_mbx(T_CMBX* pk_cmbx);
```

**Overview:** Creates a mailbox with an automatically assigned mailbox ID.

**Arguments:**
- `pk_cmbx` -- Pointer to the mailbox creation packet

**Return value:** `ER_ID` -- The created mailbox ID, or an error code

**Processing:** Calls `syscall(-TFN_ACRE_MBX, pk_cmbx)`.

---

#### del_mbx

```c
ER del_mbx(ID mbxid);
```

**Overview:** Deletes a mailbox.

**Arguments:**
- `mbxid` -- Mailbox ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEL_MBX, mbxid)`.

---

#### snd_mbx

```c
ER snd_mbx(ID mbxid, T_MSG* pk_msg);
```

**Overview:** Sends a message to a mailbox.

**Arguments:**
- `mbxid` -- Mailbox ID
- `pk_msg` -- Pointer to the message to send

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_SND_MBX, mbxid, pk_msg)`.

---

#### rcv_mbx

```c
ER rcv_mbx(ID mbxid, T_MSG** ppk_msg);
```

**Overview:** Receives a message from a mailbox (wait forever).

**Arguments:**
- `mbxid` -- Mailbox ID
- `ppk_msg` -- Where the received message pointer is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_RCV_MBX, mbxid, ppk_msg)`.

---

#### prcv_mbx

```c
ER prcv_mbx(ID mbxid, T_MSG** ppk_msg, TMO tmout);
```

**Overview:** Receives a message from a mailbox (polling).

**Arguments:**
- `mbxid` -- Mailbox ID
- `ppk_msg` -- Where the received message pointer is stored
- `tmout` -- Timeout value (milliseconds)

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_PRCV_MBX, mbxid, ppk_msg, tmout)`.

**Note:** In the ITRON specification, `prcv_mbx` is polling (no timeout), but this implementation takes a timeout argument. The signature may differ from the specification.

---

#### ref_mbx

```c
ER ref_mbx(ID mbxid, T_RMBX* pk_rmbx);
```

**Overview:** References the state of a mailbox.

**Arguments:**
- `mbxid` -- Mailbox ID
- `pk_rmbx` -- Pointer to where the mailbox state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_MBX, mbxid, pk_rmbx)`.

## Notes

- Semaphores: 9 functions (cre/acre/del/sig/isig/wai/pol/twai/ref)
- Event flags: 10 functions (cre/acre/del/set/iset/clr/wai/pol/twai/ref). `iset_flg` is an empty stub.
- Data queues: 13 functions (cre/acre/del/snd/psnd/tsnd/fsnd/ipsnd/ifsnd/rcv/prcv/trcv/ref). `ipsnd_dtq` is disabled with `#if 0`, and `ifsnd_dtq` is an empty stub.
- Mailboxes: 7 functions (cre/acre/del/snd/rcv/prcv/ref).
- The argument name of `ifsnd_dtq` is `ddtqid` (with a duplicated d).
