# lib_mbf.c

Target file: `lib/lib_mbf.c`

## Overview

A file that provides the user library wrappers for the ITRON APIs related to mutexes, message buffers, rendezvous, fixed-size memory pools, and variable-size memory pools. All functions call the kernel's system call handlers through `syscall()`. The sign-inverted value of the function code (TFN_xxx) defined in `itron.h` is passed as the first argument of `syscall()`.

## Function Reference

### Mutexes (8 functions)

#### cre_mtx

```c
ER cre_mtx(ID mtxid, T_CMTX* pk_cmtx);
```

**Overview:** Creates a mutex.

**Arguments:**
- `mtxid` -- Mutex ID
- `pk_cmtx` -- Pointer to the mutex creation packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_CRE_MTX, mtxid, pk_cmtx)`.

---

#### acre_mtx

```c
ER_ID acre_mtx(T_CMTX* pk_cmtx);
```

**Overview:** Creates a mutex with an automatically assigned mutex ID.

**Arguments:**
- `pk_cmtx` -- Pointer to the mutex creation packet

**Return value:** `ER_ID` -- The created mutex ID, or an error code

**Processing:** Calls `syscall(-TFN_ACRE_MTX, pk_cmtx)`.

---

#### del_mtx

```c
ER del_mtx(ID mtxid);
```

**Overview:** Deletes a mutex.

**Arguments:**
- `mtxid` -- Mutex ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEL_MTX, mtxid)`.

---

#### loc_mtx

```c
ER loc_mtx(ID mtxid);
```

**Overview:** Locks a mutex (wait forever).

**Arguments:**
- `mtxid` -- Mutex ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_LOC_MTX, mtxid)`.

---

#### ploc_mtx

```c
ER ploc_mtx(ID mtxid);
```

**Overview:** Locks a mutex (polling).

**Arguments:**
- `mtxid` -- Mutex ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_PLOC_MTX, mtxid)`.

---

#### tloc_mtx

```c
ER tloc_mtx(ID mtxid, TMO tmout);
```

**Overview:** Locks a mutex with a timeout.

**Arguments:**
- `mtxid` -- Mutex ID
- `tmout` -- Timeout value (milliseconds)

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_TLOC_MTX, mtxid, tmout)`.

---

#### unl_mtx

```c
ER unl_mtx(ID mtxid);
```

**Overview:** Unlocks a mutex.

**Arguments:**
- `mtxid` -- Mutex ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_UNL_MTX, mtxid)`.

---

#### ref_mtx

```c
ER ref_mtx(ID mtxid, T_RMTX* pk_rmtx);
```

**Overview:** References the state of a mutex.

**Arguments:**
- `mtxid` -- Mutex ID
- `pk_rmtx` -- Pointer to where the mutex state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_MTX, mtxid, pk_rmtx)`.

---

### Message Buffers (10 functions)

#### cre_mbf

```c
ER cre_mbf(ID mbfid, T_CMBF* pk_cmbf);
```

**Overview:** Creates a message buffer.

**Arguments:**
- `mbfid` -- Message buffer ID
- `pk_cmbf` -- Pointer to the message buffer creation packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_CRE_MBF, mbfid, pk_cmbf)`.

---

#### acre_mbf

```c
ER_ID acre_mbf(T_CMBF* pk_cmbf);
```

**Overview:** Creates a message buffer with an automatically assigned message buffer ID.

**Arguments:**
- `pk_cmbf` -- Pointer to the message buffer creation packet

**Return value:** `ER_ID` -- The created message buffer ID, or an error code

**Processing:** Calls `syscall(-TFN_ACRE_MBF, pk_cmbf)`.

---

#### del_mbf

```c
ER del_mbf(ID mbfid);
```

**Overview:** Deletes a message buffer.

**Arguments:**
- `mbfid` -- Message buffer ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEL_MBF, mbfid)`.

---

#### snd_mbf

```c
ER snd_mbf(ID mbfid, VP msg, UINT msgsz);
```

**Overview:** Sends a message to a message buffer (wait forever).

**Arguments:**
- `mbfid` -- Message buffer ID
- `msg` -- Start address of the message to send
- `msgsz` -- Size of the message to send (bytes)

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_SND_MBF, mbfid, msg, msgsz)`.

---

#### psnd_mbf

```c
ER psnd_mbf(ID mbfid, VP msg, UINT msgsz);
```

**Overview:** Sends a message to a message buffer (polling).

**Arguments:**
- `mbfid` -- Message buffer ID
- `msg` -- Start address of the message to send
- `msgsz` -- Size of the message to send (bytes)

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_PSND_MBF, mbfid, msg, msgsz)`.

---

#### tsnd_mbf

```c
ER tsnd_mbf(ID mbfid, VP msg, UINT msgsz, TMO tmout);
```

**Overview:** Sends a message to a message buffer with a timeout.

**Arguments:**
- `mbfid` -- Message buffer ID
- `msg` -- Start address of the message to send
- `msgsz` -- Size of the message to send (bytes)
- `tmout` -- Timeout value (milliseconds)

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_TSND_MBF, mbfid, msg, msgsz, tmout)`.

---

#### rcv_mbf

```c
ER_UINT rcv_mbf(ID mbfid, VP msg);
```

**Overview:** Receives a message from a message buffer (wait forever).

**Arguments:**
- `mbfid` -- Message buffer ID
- `msg` -- Address where the received message is stored

**Return value:** `ER_UINT` -- Size of the received message (on success), or an error code (negative value)

**Processing:** Calls `syscall(-TFN_RCV_MBF, mbfid, msg)`.

**Special notes:** The return value is `ER_UINT`, and on normal completion it returns the number of bytes of the received message.

---

#### prcv_mbf

```c
ER_UINT prcv_mbf(ID mbfid, VP msg);
```

**Overview:** Receives a message from a message buffer (polling).

**Arguments:**
- `mbfid` -- Message buffer ID
- `msg` -- Address where the received message is stored

**Return value:** `ER_UINT` -- Size of the received message, or an error code

**Processing:** Calls `syscall(-TFN_PRCV_MBF, mbfid, msg)`.

---

#### trcv_mbf

```c
ER_UINT trcv_mbf(ID mbfid, VP msg, TMO tmout);
```

**Overview:** Receives a message from a message buffer with a timeout.

**Arguments:**
- `mbfid` -- Message buffer ID
- `msg` -- Address where the received message is stored
- `tmout` -- Timeout value (milliseconds)

**Return value:** `ER_UINT` -- Size of the received message, or an error code

**Processing:** Calls `syscall(-TFN_TRCV_MBF, mbfid, msg, tmout)`.

---

#### ref_mbf

```c
ER ref_mbf(ID mbfid, T_RMBF* pk_rmbf);
```

**Overview:** References the state of a message buffer.

**Arguments:**
- `mbfid` -- Message buffer ID
- `pk_rmbf` -- Pointer to where the message buffer state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_MBF, mbfid, pk_rmbf)`.

---

### Rendezvous (12 functions)

#### cre_por

```c
ER cre_por(ID porid, T_CPOR* pk_cpor);
```

**Overview:** Creates a rendezvous port.

**Arguments:**
- `porid` -- Port ID
- `pk_cpor` -- Pointer to the port creation packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_CRE_POR, porid, pk_cpor)`.

---

#### acre_por

```c
ER_ID acre_por(T_CPOR* pk_cpor);
```

**Overview:** Creates a rendezvous port with an automatically assigned port ID.

**Arguments:**
- `pk_cpor` -- Pointer to the port creation packet

**Return value:** `ER_ID` -- The created port ID, or an error code

**Processing:** Calls `syscall(-TFN_ACRE_POR, pk_cpor)`.

---

#### del_por

```c
ER del_por(ID porid);
```

**Overview:** Deletes a rendezvous port.

**Arguments:**
- `porid` -- Port ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEL_POR, porid)`.

---

#### cal_por

```c
ER_UINT cal_por(ID porid, RDVPTN calptn, VP msg, UINT cmsgsz);
```

**Overview:** Calls a rendezvous (wait forever).

**Arguments:**
- `porid` -- Port ID
- `calptn` -- Call bit pattern
- `msg` -- Start address of the message (used for both sending and receiving)
- `cmsgsz` -- Size of the call message

**Return value:** `ER_UINT` -- Size of the reply message (on success), or an error code

**Processing:** Calls `syscall(-TFN_CAL_POR, porid, calptn, msg, cmsgsz)`.

---

#### tcal_por

```c
ER_UINT tcal_por(ID porid, RDVPTN calptn, VP msg, UINT cmsgsz, TMO tmout);
```

**Overview:** Calls a rendezvous with a timeout.

**Arguments:**
- `porid` -- Port ID
- `calptn` -- Call bit pattern
- `msg` -- Start address of the message
- `cmsgsz` -- Size of the call message
- `tmout` -- Timeout value (milliseconds)

**Return value:** `ER_UINT` -- Size of the reply message, or an error code

**Processing:** Calls `syscall(-TFN_TCAL_POR, porid, calptn, msg, cmsgsz, tmout)`.

---

#### acp_por

```c
ER_UINT acp_por(ID porid, RDVPTN acpptn, RDVNO* p_rdvno, VP msg);
```

**Overview:** Accepts a rendezvous (wait forever).

**Arguments:**
- `porid` -- Port ID
- `acpptn` -- Accept bit pattern
- `p_rdvno` -- Pointer to where the rendezvous number is stored
- `msg` -- Address where the received message is stored

**Return value:** `ER_UINT` -- Size of the call message, or an error code

**Processing:** Calls `syscall(-TFN_ACP_POR, porid, acpptn, p_rdvno, msg)`.

---

#### pacp_por

```c
ER_UINT pacp_por(ID porid, RDVPTN acpptn, RDVNO* p_rdvno, VP msg);
```

**Overview:** Accepts a rendezvous (polling).

**Arguments:**
- `porid` -- Port ID
- `acpptn` -- Accept bit pattern
- `p_rdvno` -- Pointer to where the rendezvous number is stored
- `msg` -- Address where the received message is stored

**Return value:** `ER_UINT` -- Size of the call message, or an error code

**Processing:** Calls `syscall(-TFN_PACP_POR, porid, acpptn, p_rdvno, msg)`.

---

#### tacp_por

```c
ER_UINT tacp_por(ID porid, RDVPTN acpptn, RDVNO* p_rdvno, VP msg, TMO tmout);
```

**Overview:** Accepts a rendezvous with a timeout.

**Arguments:**
- `porid` -- Port ID
- `acpptn` -- Accept bit pattern
- `p_rdvno` -- Pointer to where the rendezvous number is stored
- `msg` -- Address where the received message is stored
- `tmout` -- Timeout value (milliseconds)

**Return value:** `ER_UINT` -- Size of the call message, or an error code

**Processing:** Calls `syscall(-TFN_TACP_POR, porid, acpptn, p_rdvno, msg, tmout)`.

---

#### fwd_por

```c
ER fwd_por(ID porid, RDVPTN calptn, RDVNO rdvno, VP msg, UINT cmsgsz);
```

**Overview:** Forwards a rendezvous.

**Arguments:**
- `porid` -- Destination port ID
- `calptn` -- Call bit pattern
- `rdvno` -- Rendezvous number
- `msg` -- Start address of the message
- `cmsgsz` -- Size of the message

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_FWD_POR, porid, calptn, rdvno, msg, cmsgsz)`.

---

#### rpl_rdv

```c
ER rpl_rdv(RDVNO rdvno, VP msg, UINT rmsgsz);
```

**Overview:** Replies to a rendezvous.

**Arguments:**
- `rdvno` -- Rendezvous number
- `msg` -- Start address of the reply message
- `rmsgsz` -- Size of the reply message

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_RPL_RDV, rdvno, msg, rmsgsz)`.

---

#### ref_por

```c
ER ref_por(ID porid, T_RPOR* pk_rpor);
```

**Overview:** References the state of a rendezvous port.

**Arguments:**
- `porid` -- Port ID
- `pk_rpor` -- Pointer to where the port state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_POR, porid, pk_rpor)`.

---

#### ref_rdv

```c
ER ref_rdv(RDVNO rdvno, T_RRDV* pk_rrdv);
```

**Overview:** References the state of a rendezvous.

**Arguments:**
- `rdvno` -- Rendezvous number
- `pk_rrdv` -- Pointer to where the rendezvous state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_RDV, rdvno, pk_rrdv)`.

---

### Fixed-Size Memory Pools (8 functions)

#### cre_mpf

```c
ER cre_mpf(ID mpfid, T_CMPF* pk_cmpf);
```

**Overview:** Creates a fixed-size memory pool.

**Arguments:**
- `mpfid` -- Memory pool ID
- `pk_cmpf` -- Pointer to the memory pool creation packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_CRE_MPF, mpfid, pk_cmpf)`.

---

#### acre_mpf

```c
ER_ID acre_mpf(T_CMPF* pk_cmpf);
```

**Overview:** Creates a fixed-size memory pool with an automatically assigned memory pool ID.

**Arguments:**
- `pk_cmpf` -- Pointer to the memory pool creation packet

**Return value:** `ER_ID` -- The created memory pool ID, or an error code

**Processing:** Calls `syscall(-TFN_ACRE_MPF, pk_cmpf)`.

---

#### del_mpf

```c
ER del_mpf(ID mpfid);
```

**Overview:** Deletes a fixed-size memory pool.

**Arguments:**
- `mpfid` -- Memory pool ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEL_MPF, mpfid)`.

---

#### get_mpf

```c
ER get_mpf(ID mpfid, VP* p_blk);
```

**Overview:** Gets a fixed-size memory block (wait forever).

**Arguments:**
- `mpfid` -- Memory pool ID
- `p_blk` -- Where the start address of the obtained memory block is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_GET_MPF, mpfid, p_blk)`.

---

#### pget_mpf

```c
ER pget_mpf(ID mpfid, VP* p_blk);
```

**Overview:** Gets a fixed-size memory block (polling).

**Arguments:**
- `mpfid` -- Memory pool ID
- `p_blk` -- Where the start address of the obtained memory block is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_PGET_MPF, mpfid, p_blk)`.

---

#### tget_mpf

```c
ER tget_mpf(ID mpfid, VP* p_blk, TMO tmout);
```

**Overview:** Gets a fixed-size memory block with a timeout.

**Arguments:**
- `mpfid` -- Memory pool ID
- `p_blk` -- Where the start address of the obtained memory block is stored
- `tmout` -- Timeout value (milliseconds)

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_TGET_MPF, mpfid, p_blk, tmout)`.

---

#### rel_mpf

```c
ER rel_mpf(ID mpfid, VP blk);
```

**Overview:** Releases a fixed-size memory block.

**Arguments:**
- `mpfid` -- Memory pool ID
- `blk` -- Start address of the memory block to release

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REL_MPF, mpfid, blk)`.

---

#### ref_mpf

```c
ER ref_mpf(ID mpfid, T_RMPF* pk_rmpf);
```

**Overview:** References the state of a fixed-size memory pool.

**Arguments:**
- `mpfid` -- Memory pool ID
- `pk_rmpf` -- Pointer to where the memory pool state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_MPF, mpfid, pk_rmpf)`.

---

### Variable-Size Memory Pools (8 functions)

#### cre_mpl

```c
ER cre_mpl(ID mplid, T_CMPL* pk_cmpl);
```

**Overview:** Creates a variable-size memory pool.

**Arguments:**
- `mplid` -- Memory pool ID
- `pk_cmpl` -- Pointer to the memory pool creation packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_CRE_MPL, mplid, pk_cmpl)`.

---

#### acre_mpl

```c
ER acre_mpl(T_CMPL* pk_cmpl);
```

**Overview:** Creates a variable-size memory pool with an automatically assigned memory pool ID.

**Arguments:**
- `pk_cmpl` -- Pointer to the memory pool creation packet

**Return value:** `ER` -- Error code (`ER_ID` in the ITRON specification, but type `ER` in this implementation)

**Processing:** Calls `syscall(-TFN_ACRE_MPL, pk_cmpl)`.

**Special notes:** In the ITRON specification, the return value of `acre_mpl` is `ER_ID` (it returns the automatically assigned ID), but in this implementation it is declared as type `ER`.

---

#### del_mpl

```c
ER del_mpl(ID mplid);
```

**Overview:** Deletes a variable-size memory pool.

**Arguments:**
- `mplid` -- Memory pool ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEL_MPL, mplid)`.

---

#### get_mpl

```c
ER get_mpl(ID mplid, UINT blksz, VP* p_blk);
```

**Overview:** Gets a variable-size memory block (wait forever).

**Arguments:**
- `mplid` -- Memory pool ID
- `blksz` -- Size of the requested memory block (bytes)
- `p_blk` -- Where the start address of the obtained memory block is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_GET_MPL, mplid, blksz, p_blk)`.

---

#### pget_mpl

```c
ER pget_mpl(ID mplid, UINT blksz, VP* p_blk);
```

**Overview:** Gets a variable-size memory block (polling).

**Arguments:**
- `mplid` -- Memory pool ID
- `blksz` -- Size of the requested memory block (bytes)
- `p_blk` -- Where the start address of the obtained memory block is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_PGET_MPL, mplid, blksz, p_blk)`.

---

#### tget_mpl

```c
ER tget_mpl(ID mplid, UINT blksz, VP* p_blk, TMO tmout);
```

**Overview:** Gets a variable-size memory block with a timeout.

**Arguments:**
- `mplid` -- Memory pool ID
- `blksz` -- Size of the requested memory block (bytes)
- `p_blk` -- Where the start address of the obtained memory block is stored
- `tmout` -- Timeout value (milliseconds)

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_TGET_MPL, mplid, blksz, p_blk, tmout)`.

---

#### rel_mpl

```c
ER rel_mpl(ID mplid, VP blk);
```

**Overview:** Releases a variable-size memory block.

**Arguments:**
- `mplid` -- Memory pool ID
- `blk` -- Start address of the memory block to release

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REL_MPL, mplid, blk)`.

---

#### ref_mpl

```c
ER ref_mpl(ID mplid, T_RMPL* pk_rmpl);
```

**Overview:** References the state of a variable-size memory pool.

**Arguments:**
- `mplid` -- Memory pool ID
- `pk_rmpl` -- Pointer to where the memory pool state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_MPL, mplid, pk_rmpl)`.

## Notes

- 46 functions in total.
- Mutexes: 8 functions (cre/acre/del/loc/ploc/tloc/unl/ref).
- Message buffers: 10 functions (cre/acre/del/snd/psnd/tsnd/rcv/prcv/trcv/ref). `rcv_mbf`, `prcv_mbf`, and `trcv_mbf` have a return value of `ER_UINT` and return the number of bytes of the received message on normal completion.
- Rendezvous: 12 functions (cre/acre/del/cal/tcal/acp/pacp/tacp/fwd/rpl/ref_por/ref_rdv). `cal_por`, `acp_por`, `pacp_por`, and `tacp_por` have a return value of `ER_UINT`.
- Fixed-size memory pools: 8 functions (cre/acre/del/get/pget/tget/rel/ref).
- Variable-size memory pools: 8 functions (cre/acre/del/get/pget/tget/rel/ref). Note that the return type of `acre_mpl` is `ER` (`ER_ID` in the specification).
- Difference between fixed-size and variable-size memory pools: fixed-size (`mpf`) does not specify the block size when getting a block (it is decided at creation time). Variable-size (`mpl`) specifies the size with `blksz` when getting a block.
