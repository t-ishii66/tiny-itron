# Kernel: Tasks and the Scheduler

This document explains how a μITRON 4.0 task is represented, in what order tasks run, and how they wait and are woken up.
The files covered are `kernel/kernel.h`, `kernel/sched.c`, and `kernel/sys_tsk.c`.
The mechanism by which the CPU actually switches tasks (swapping stacks) is explained in
[interrupt.md §11](interrupt.md#11-context-switch).

---

## 1. μITRON and tasks

μITRON is a specification for real-time operating systems for embedded devices.
This kernel follows the names, arguments, function codes, and error codes of μITRON 4.0 service calls (`cre_tsk`, `slp_tsk`, etc.).
However, it implements only what the demo needs,
with error detection omitted (§8).

A task is the unit of execution in μITRON. Each task has the following.

- A task ID (1-16)
- A priority (1 is the highest, 16 is the lowest)
- A state (running, ready, waiting, etc.)
- Two stacks of its own (one for user and one for kernel. [interrupt.md §10](interrupt.md#10-entering-ring-3))

---

## 2. Task states

```
              act_tsk / cre_tsk(TA_ACT)        schedule()
  TTS_DMT ──────────────────────────▶ TTS_RDY ───────────▶ TTS_RUN
 (dormant)     make_ready()            (ready)   ◀─────────── (running)
                                         ▲     another task chosen │
                                         │                         │ slp_tsk etc.
                             wup_tsk etc.│                         │ make_wait()
                             make_ready()│                         ▼
                                         └──────────────────── TTS_WAI
                                                                 (waiting)
```

| State | Meaning |
|------|------|
| `TTS_NON` | Not created. At boot, all of `tsk[]` is 0 = `TTS_NON` (.bss) |
| `TTS_DMT` | Created but not yet started |
| `TTS_RDY` | Can run at any time, but has not been assigned a CPU |
| `TTS_RUN` | Running on a CPU. Only one per CPU |
| `TTS_WAI` | Waiting for something. What it is waiting for is in `tskwait` (`TTW_SLP`, etc.) |

There are only 4 functions in `sched.c` that change the state.

- `make_ready(id)`: makes it `TTS_RDY` (transition from dormant or waiting)
- `make_wait(id, tskwait, tmout)`: makes it `TTS_WAI`. `tmout` is the upper limit of ticks to wait, or `TMO_FEVR` (forever)
- `release_wait(id, ercd)`: ends the wait. `ercd` becomes the return value of the service call the task was waiting in (§6)
- `schedule(cpu)`: chooses the task to run next on that CPU and makes it `TTS_RUN`

`make_ready()` and `make_wait()` set `switch_request[]`.
The actual switch happens the next time the kernel is exited (`intr_return`).

---

## 3. TCB (Task Control Block)

Task information is kept in the `tsk[]` array (`T_TSK` in `kernel/kernel.h`). The index is the task ID.

| Field | Contents |
|-----------|------|
| `tskstat` | State (§2) |
| `tskwait` | When waiting, what it is waiting for (`TTW_SLP`, `TTW_SEM`, etc.) |
| `wobjid` | When waiting, which object it is waiting on (a semaphore ID, etc. §7) |
| `wait_buf` | When waiting in `rcv_dtq` / `trcv_mbf`, where to write the data that arrives (§7) |
| `tskpri` | Priority |
| `cpu` | The CPU that runs this task (0 or 1) |
| `order` | The order in which it lined up in its current "queue" (§4) |
| `wupcnt` | The number of `wup_tsk` calls not yet used (§5) |
| `lefttmo` | When waiting, the remaining ticks until timeout. `TMO_FEVR` means no timeout (§6) |
| `kern_esp` | While not running, the address of the frame saved on the kernel stack |

In GDB, `print tsk[1]` shows Task 1's state, and `print run_tskid` shows the task ID each CPU is running.

---

## 4. Scheduler

### 4.1 How it chooses

`schedule(cpu)` looks through `tsk[]` in order from 1 to 16 and chooses the task that satisfies the following conditions.

1. `cpu` is this CPU, and it is `TTS_RDY` (the running task is also temporarily put back to `TTS_RDY` for comparison)
2. It has the highest priority (the smallest number)
3. Among equal priorities, it has the smallest `order` (became ready first)

```
 Example: right after Task 1 calls slp_tsk() on CPU 0

  ID  cpu  tskstat  tskpri  order
   1   0   WAI       15      8     ← waiting, so not a candidate
   3   0   RDY       15      7     ← priority 15 with the smallest order → chosen
   5   0   RDY       16      2     ← idle task (lower priority)
```

### 4.2 First-come order by order

In the μITRON specification, ready tasks of the same priority are lined up "in the order they became ready".
Many RTOSes implement this with a linked list per priority, but this kernel does not use lists.
Instead, every time a task lines up in a queue (`make_ready()` / `make_wait()`), the serial number `order_counter` is
incremented by 1 and written to `order`. The smaller the number, the earlier it lined up.

- There are at most 16 tasks, so looking at all of them every time finishes quickly. It is easier to read than relinking lists
- The running task keeps the `order` it had when it became ready. Its number is smaller than that of
  tasks of the same priority that became ready later, so it does not lose the CPU to tasks of the same priority
- The same `order` is also used for the order of wait queues (queues of tasks waiting on a semaphore, etc.)

### 4.3 CPU affinity and idle tasks

- A task is pinned to the CPU on which the task that created it (or `main()` / `ap_main()`) is running (`tsk[].cpu`).
  Tasks for CPU 0 and for CPU 1 are in the same `tsk[]` and are distinguished only by the value of `cpu`
- In the demo, `main()` on CPU 0 creates Task 1, and `ap_main()` on CPU 1 creates Task 2.
  Task 3, created by Task 1, runs on CPU 0, and Task 4, created by Task 2, runs on CPU 1 ([smp.md](smp.md))
- Each CPU has an idle task with the lowest priority (16) that never waits (Task 5 for CPU 0,
  Task 6 for CPU 1). Even if all other tasks on that CPU enter a wait, `schedule()` can always choose the idle task.
  The idle task just spins in an empty loop in Ring 3 (`hlt` cannot be used because it is a privileged instruction)

---

## 5. Task management service calls

| Service | Behavior |
|---------|------|
| `cre_tsk(id, pk_ctsk)` | Creates a task. With the `TA_ACT` attribute, makes it `TTS_RDY` immediately. It runs on the CPU that created it |
| `act_tsk(id)` | Makes a dormant (`TTS_DMT`) task `TTS_RDY` |
| `slp_tsk()` | Waits until a `wup_tsk` comes (`TTW_SLP`) |
| `wup_tsk(id)` | Makes a task waiting in `slp_tsk` `TTS_RDY` |
| `dly_tsk(n)` | Waits n ticks (`TTW_DLY`). If n = 0, returns immediately |

### 5.1 slp_tsk and wup_tsk

A `wup_tsk` is not lost even if the other task has not called `slp_tsk` yet.
If the other task is not waiting, the wakeup request count `wupcnt` is incremented by 1.
The next time that task calls `slp_tsk`, `wupcnt` is decremented by 1 and it returns immediately without waiting.

```
 Task 1                      Task 3 (still before slp_tsk)
 wup_tsk(3)  ─────────────▶  wupcnt: 0 → 1
                             ...
                             slp_tsk(): wupcnt 1 → 0, returns without waiting
```

Task 1 and Task 3 in the demo take turns running with these two (`kernel/user.c`).

```
 Task 1                              Task 3
 cre_tsk(3), act_tsk(3) ───────────▶ slp_tsk()   wait for the first turn
 ┌▶ count and display
 │  wup_tsk(3) ─────────────────────▶ wake up
 │  slp_tsk()                         count and display
 │  wake up ◀──────────────────────── wup_tsk(1)
 └──                                  slp_tsk()
```

---

## 6. Timed waits and timeouts

### 6.1 Ticks

The unit of time is one PIT interrupt = 1 tick (1/60 second, about 16.7 ms)
([interrupt.md §5](interrupt.md#5-pit-i8254)). μITRON 4.0 recommends milliseconds, but
this kernel counts in ticks to eliminate conversion. `dly_tsk(60)` waits about 1 second.

### 6.2 Counting the remaining time

When entering a wait with a timeout, `make_wait()` writes the upper limit of the wait to `tsk[].lefttmo`.
On every PIT interrupt, `c_intr_irq0()` calls `sched_tick()`, which decrements `lefttmo` by 1 for
all tasks in timed waits. A task that reaches 0 ends its wait.

```
 PIT interrupt (every 1/60 second)
   └▶ sched_tick()
        for (id = 1..16)
          only tasks that are TTS_WAI with lefttmo != TMO_FEVR:
            lefttmo--
            when it reaches 0:
              a dly_tsk wait (TTW_DLY)  → release_wait(id, E_OK)     as scheduled
              any other wait             → release_wait(id, E_TMOUT)  the awaited event did not come
```

Many RTOSes have a "timeout queue" sorted by nearest expiry,
and get by with looking only at its head (v0.0.1 did so too). Since this kernel has only 16 tasks,
it recounts all of them every tick. It gets slower as tasks increase, but what is happening can be read as is.

### 6.3 Rewriting the return value

Depending on how the wait ends, the return value of the service call needs to change
(`E_OK` for `dly_tsk`, `E_TMOUT` for a wait that timed out).
The waiting task's EAX is in the frame saved on the kernel stack
([interrupt.md §11.4](interrupt.md#114-system-call-return-values-and-waiting)).
`release_wait()` rewrites the EAX of that frame with `proc_set_return()` (i386/proc.c), and then
calls `make_ready()`. When the task is next chosen, RESTORE_ALL puts that value back into EAX.

```
 The waiting task's kernel stack
 ┌──────────────────────────┐
 │ pt_regs: ... eax ...     │ ◀─ tsk[id].kern_esp
 └────────────▲─────────────┘
              │ proc_set_return(id, E_TMOUT) rewrites this
```

---

## 7. Semaphores, data queues, and message buffers

### 7.1 The 3 objects

| Object | What it carries | Services implemented | How the demo uses it |
|-------------|---------|-----------------|---------------|
| Semaphore (`sys_sem.c`) | A count of resources | `cre_sem`, `sig_sem`, `wai_sem`, `pol_sem` | sem 1 for mutual exclusion of `shared_count` (Task 2 and Task 3) |
| Data queue (`sys_dtq.c`) | One word of data | `cre_dtq`, `ipsnd_dtq` (for interrupt handlers), `rcv_dtq` | dtq 2 for keys, one character at a time (interrupt → Task 4) |
| Message buffer (`sys_mbf.c`) | A variable-length byte sequence (copied) | `cre_mbf`, `psnd_mbf`, `trcv_mbf` | mbf 1 for one typed line (Task 4 → Task 1) |

```
 key ─IRQ 1─▶ ipsnd_dtq ─▶ [dtq 2] ─rcv_dtq─▶ Task 4 ─psnd_mbf─▶ [mbf 1] ─trcv_mbf─▶ Task 1
```

The IDs for each are 1-4 (`MAX_SEMID`, etc.). The demo uses only 1 and 2; the rest are left free for experiments.
For the data area, passing `NULL` in the creation packet uses a static array in the kernel
(up to 16 words for a data queue, 256 bytes for a message buffer).

### 7.2 Wait queues

All three have the same shape: "if the other side has not come yet, wait" and "if the other side is waiting, hand it over directly and wake it".
Like the task queue, the wait queue is also represented with `tsk[]` without building a list.

- The waiting side: writes what (`tskwait`) and
  which one (`wobjid`) it waits for into the TCB, as in `make_wait(self, TTW_SEM, semid, tmout)`
- The waking side: with `first_waiter(TTW_SEM, semid)`, finds the task with the smallest `order`
  (the one that started waiting earliest) among those waiting on that condition, and wakes it with `release_wait()`

```
 Example: when semaphore 1 has 0 resources

  Task 3: wai_sem(1)  → no resource → make_wait(3, TTW_SEM, 1, TMO_FEVR)
  Task 2: sig_sem(1)  → first_waiter(TTW_SEM, 1) = 3
                      → release_wait(3, E_OK)    hand directly to Task 3 without counting the resource
  Task 3: wai_sem(1) returns with E_OK
```

For every object, the wait queue order is first-come (`TA_TFIFO`) only.
To make it priority order (`TA_TPRI`), `first_waiter()` would just need to compare priority first, the same way as `schedule()`.

### 7.3 Passing data

`rcv_dtq` and `trcv_mbf` receive the location for the data (the user's buffer) as an argument.
If the receiving side enters the wait first, the sending side needs to know that address.
So, when entering the wait, the buffer address is written into the TCB's `wait_buf`, and
the sending side (`sys_ipsnd_dtq()` / `sys_psnd_mbf()`) writes directly there before calling `release_wait()`.

```
 Task 1: trcv_mbf(1, line, 20)  → no message
           tsk[1].wait_buf = line;  make_wait(1, TTW_RMBF, 1, 20)
 Task 4: psnd_mbf(1, "hi", 2)   → first_waiter(TTW_RMBF, 1) = 1
           copy "hi" into line;  release_wait(1, 2)
 Task 1: trcv_mbf returns 2 (the number of bytes received)
         if nothing comes within 20 ticks, sched_tick() calls release_wait(1, E_TMOUT)
```

The kernel and user tasks are in the same address space, so the kernel can write directly to the user's buffer.

### 7.4 Buffer shape

When no one is waiting on the other side, data accumulates in the object's ring buffer.

- Data queue: a ring of `dtqcnt` words. Represented by `head` (the oldest data) and `count` (the number of items)
- Message buffer: a ring of `mbfsz` bytes. For each message, "length (4-byte UINT) + body" is written

```
 Message buffer
 ┌────────┬───────┬────────┬─────┬──────────────┐
 │ len 5  │ hello │ len 2  │ hi  │   (free)     │
 └────────┴───────┴────────┴─────┴──────────────┘
 ▲ head (oldest)                   ▲ head + used   (both wrap around at mbfsz)
```

When the ring is full, `ipsnd_dtq` / `psnd_mbf` do not send and return `E_TMOUT` (the key is discarded).

---

## 8. Differences from the μITRON 4.0 specification

To keep the code short and readable, the following points depart from the specification. The same is written at the top of each source file.

- Errors in IDs, arguments, or states are not detected (`E_ID`, `E_PAR`, `E_OBJ`, `E_NOEXS`, `E_QOVR` are not returned)
- `TSK_SELF` (specifying the own task) is not accepted
- `act_tsk` on a task that is not dormant is ignored (activation requests are not queued)
- A task function must not return (`ext_tsk` is not implemented)
- The unit of time is ticks (about 16.7 ms), not milliseconds
- Wait queues are first-come (`TA_TFIFO`) only. `TA_TPRI` is not implemented
- It is not detected when `sig_sem` exceeds `maxsem`. It is not detected when `psnd_mbf` exceeds `maxmsz`

The service calls that are not implemented are as follows. All of them are variations of the same "wait queue + wakeup"
as sem / dtq / mbf, so after reading §7 you can add them yourself.

| Category | Not implemented |
|------|--------|
| Task | `ext_tsk`, `ter_tsk`, `chg_pri`, `ref_tsk`, `tslp_tsk`, `rel_wai`, `sus_tsk`, etc. |
| Semaphore | `twai_sem`, `del_sem`, `ref_sem` |
| Data queue | `snd_dtq`, `psnd_dtq`, `tsnd_dtq`, `prcv_dtq`, `trcv_dtq`, etc. |
| Message buffer | `snd_mbf`, `tsnd_mbf` (waiting on the sending side), `rcv_mbf`, `prcv_mbf` (`trcv_mbf` can substitute) |
| Other objects | Event flags, mailboxes, mutexes, rendezvous, memory pools, cyclic and alarm handlers |

---

## Related documents

- [interrupt.md](interrupt.md) — System call entry, context switch, TSS, keyboard interrupt
- [smp.md](smp.md) — Two CPUs, APIC timer, kernel lock
- [boot.md](boot.md) — Booting up to `main()`
