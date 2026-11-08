# floppy.md

Target files: `i386/floppy.c`, `i386/floppy.h`, `i386/floppyP.h`

## Overview

The floppy disk controller (FDC) driver. Reads and writes a 3.5-inch 1.44MB floppy disk using DMA transfers. It includes issuing FDC commands, seek, recalibrate, motor control, and setting up ISA DMA (channel 2).

At present, many debug printk outputs remain, and it is in a work-in-progress state.

## Constants and Macros

### FDC Commands (floppyP.h)

| Constant | Value | Description |
|------|------|------|
| `FDC_SEEK` | `0x0f` | Seek command |
| `FDC_READ` | `0xe6` | Read data command (MT+MFM+SK) |
| `FDC_WRITE` | `0xc5` | Write data command (MT+MFM) |
| `FDC_SENSE` | `0x08` | Sense interrupt status command |
| `FDC_RECALIBRATE` | `0x07` | Recalibrate command (seek to cylinder 0) |
| `FDC_SPECIFY` | `0x03` | Specify command (sets step rate, etc.) |

### Disk Geometry (floppyP.h)

| Constant | Value | Description |
|------|------|------|
| `SECTOR_SIZE` | `512` | Sector size (bytes) |
| `N_SECT` / `N_SECTOR` | `18` | Number of sectors per track (0-17; sector numbers are 1-18) |
| `N_CYL` / `N_CYLINDER` | `80` | Number of cylinders (0-79) |
| `N_HEAD` | `2` | Number of heads (0-1) |

### FDC Parameters (floppyP.h)

| Constant | Value | Description |
|------|------|------|
| `GAP` | `0x2a` | Gap length (GPL: gap 3 size for read/write) |
| `DTL` | `0xff` | Data length (ignored when the sector size is N=2) |
| `SPEC_1` | `0xcf` | Specify byte 1 (SRT=0xC, HUT=0xF) |
| `SPEC_2` | `0x10` | Specify byte 2 (HLT=0x08, ND=0) |

### Error Codes (floppyP.h)

| Constant | Value | Description |
|------|------|------|
| `ERR_SEEK` | `-1` | Seek error |
| `ERR_TRANS` | `-2` | Transfer error |
| `ERR_STAT` | `-3` | Status error |
| `ERR_RECALIBRATE` | `-4` | Recalibrate error |
| `ERR_WPROTECT` | `-5` | Write-protect error |
| `ERR_DRIVE` | `-6` | Drive error |

### Status Flags (floppyP.h)

| Constant | Value | Description |
|------|------|------|
| `MASTER` | `0x80` | Main status register: data ready in the FDC→CPU direction |
| `DIRECTION` | `0x40` | Main status register: data direction (1=FDC→CPU) |
| `CTL_ACCEPTING` | `0x80` | Ready to accept commands (same value as MASTER) |
| `CTL_BUSY` | `0x10` | FDC busy state |
| `ENABLE_IF` | `0x0c` | DOR register: DMA/interrupts enabled + reset released |

### DMA Modes (floppyP.h)

| Constant | Value | Description |
|------|------|------|
| `DMA_READ` | `0x46` | DMA read mode (memory→I/O, single transfer, channel 2) |
| `DMA_WRITE` | `0x4a` | DMA write mode (I/O→memory, single transfer, channel 2) |

### Retries and Results (floppyP.h)

| Constant | Value | Description |
|------|------|------|
| `MAX_RESULTS` | `15` | Maximum number of reads in the result phase |
| `MAX_RETRY` | `5` | Number of retries for command output |

### Macros (floppy.h)

| Macro | Expands to | Description |
|--------|--------|------|
| `fdc_read(n, buf)` | `fdc_rw(n, buf, 0)` | Sector read |
| `fdc_wriet(n, buf)` | `fdc_rw(n, buf, 1)` | Sector write (typo: `fdc_wriet` -- `fdc_write` is correct) |

### io.h (I/O Port Addresses)

| Constant | Value | Description |
|------|------|------|
| `IO_FDC_CMD` | `0x3f0` | FDC command port base |
| `IO_FDC_DOR` | `0x3f2` | Digital output register (motor control, drive select) |
| `IO_FDC_STAT` | `0x3f4` | Main status register |
| `IO_FDC_DATA` | `0x3f5` | Data register (command/result bytes) |

### DMA I/O Port Addresses (io.h)

| Constant | Value | Description |
|------|------|------|
| `IO_DMA_INIT` | `0x00a` | DMA mask register |
| `IO_DMA_STAT1` | `0x00b` | DMA mode register |
| `IO_DMA_STAT2` | `0x00c` | DMA flip-flop clear |
| `IO_DMA_ADDR` | `0x004` | DMA channel 2 address register |
| `IO_DMA_COUNT` | `0x005` | DMA channel 2 count register |
| `IO_DMA_TOP` | `0x081` | DMA channel 2 page register (upper address) |

## Structures and Types

None.

## Global Variables

### floppyP.h (static variables)

| Variable name | Type | Initial value | Description |
|--------|------|--------|------|
| `fdc_sleep_val` | `int` | Uninitialized | Flag for waiting on interrupts. Set to 1 by `fdc_sleep`, which busy-waits until it is cleared to 0 by `fdc_intr` |
| `fdc_need_reset` | `int` | `0` | FDC reset-needed flag. While a reset is needed, `fdc_out` returns an error |
| `fdc_motor` | `int` | `0` | Motor state |
| `fdc_goal` | `int` | `0` | Target cylinder |

## Function Reference

### fdc_init

```c
void fdc_init(void);
```

**Summary:** Initializes the FDC. Currently a placeholder (empty implementation).

**Arguments:** None

**Return value:** None

**Processing:** None (empty function)

**Caller:** Unused

**Notes:**
- The actual initialization of the FDC is done by `fdc_reset()`.

---

### fdc_rw

```c
int fdc_rw(long addr, char* buf, int mode);
```

**Summary:** Converts a logical sector address to CHS and reads or writes the specified sector via DMA transfer.

**Arguments:**

| Parameter | Type | Description |
|------------|------|------|
| `addr` | `long` | Logical sector address (LBA) |
| `buf` | `char*` | Address of the transfer destination/source buffer |
| `mode` | `int` | 0 = read, 1 = write |

**Return value:**

| Value | Description |
|------|------|
| `0` | Success |
| `-1` | Seek or result error |

**Processing:**

1. LBA→CHS conversion:
   - Cylinder `c = addr / (N_HEAD * N_SECTOR)`
   - Offset within head `h2 = addr - c * (N_HEAD * N_SECTOR)`
   - Head `h = h2 / N_SECTOR`
   - Sector `s = h2 - h * N_SECTOR + 1` (sector numbers start at 1)
2. Start the motor with `fdc_start_motor()`
3. Seek to the target cylinder with `fdc_seek(c, h, s)`. On failure, recalibrate and return -1
4. DMA setup:
   - Read: `dma_setup(buf, DMA_READ)` + `fdc_out(FDC_READ)`
   - Write: `dma_setup(buf, DMA_WRITE)` + `fdc_out(FDC_WRITE)`
5. Output FDC command parameters: head/drive, cylinder, head, sector, size (N=2: 512 bytes), sector count (18), GAP, DTL
6. Wait for the interrupt with `fdc_sleep()`
7. Read the result phase with `fdc_result()`; on error, return -1

**Callers:** `fdc_read()` macro, `fdc_wriet()` macro

**Notes:**
- Due to ISA DMA constraints, the buffer address must be below 16MB (uses `FDC_BUFFER = 0x10000` from addr.h).
- Debug printk calls remain.

---

### fdc_result

```c
int fdc_result(void);
```

**Summary:** Reads the bytes of the FDC result phase.

**Arguments:** None

**Return value:**

| Value | Description |
|------|------|
| `0` | Success (the FDC is no longer busy) |
| `ERR_STAT` (`-3`) | Status error |

**Processing:**

1. Loop up to `MAX_RESULTS` (15) times:
   - Read the status register and check the `MASTER` bit
   - Check the `DIRECTION` bit (FDC→CPU direction)
   - Read a result byte from the data register (discarded)
   - After a short delay, recheck the status register
   - If `CTL_BUSY` is 0, return 0 as success
2. If the maximum count is exceeded, return `ERR_STAT`

**Caller:** `fdc_rw()`

**Notes:**
- Debug printk calls remain. Some error-handling code is unreachable due to `continue`.

---

### fdc_out

```c
int fdc_out(unsigned char cmd);
```

**Summary:** Sends a command or parameter byte to the FDC.

**Arguments:**

| Parameter | Type | Description |
|------------|------|------|
| `cmd` | `unsigned char` | Command/parameter byte to send |

**Return value:**

| Value | Description |
|------|------|
| `0` | Success |
| `-1` | Error (reset needed or retries exceeded) |

**Processing:**

1. If `fdc_need_reset` is set, return an error
2. Loop up to `MAX_RETRY` (5) times:
   - Read the status register and check `MASTER | DIRECTION`
   - If the FDC can accept commands (`CTL_ACCEPTING`), output the command to the data register and succeed
   - If it cannot accept, retry after a long delay (a 1,000,000-cycle loop)
3. If the retries are exceeded, return an error

**Callers:** `fdc_rw()`, `fdc_seek()`, `fdc_recalibrate()`, `fdc_reset()`

**Notes:**
- Because it retries using busy-waiting, it is not suitable for use in interrupt context.

---

### fdc_intr

```c
int fdc_intr(void);
```

**Summary:** The FDC interrupt service routine (ISR). Clears the sleep flag to release the busy-wait.

**Arguments:** None

**Return value:** Always `0`

**Processing:**

1. Set `fdc_sleep_val` to 0

**Caller:** `c_intr_irq6()` (`i386/interrupt.c`) -- IRQ6 interrupt handler

**Notes:**
- A very simple implementation. It only terminates the busy-wait loop in `fdc_sleep()`.

---

### fdc_sleep

```c
void fdc_sleep(int* val);
```

**Summary:** Waits for an FDC interrupt by busy-waiting.

**Arguments:**

| Parameter | Type | Description |
|------------|------|------|
| `val` | `int*` | Pointer to the sleep flag (`fdc_sleep_val`) |

**Return value:** None

**Processing:**

1. Set `*val` to 1
2. Busy-wait loop until `*val` becomes 0 (until `fdc_intr` clears it on interrupt)

**Callers:** `fdc_rw()`, `fdc_seek()`, `fdc_recalibrate()`, `fdc_reset()`

**Notes:**
- This is a busy-wait, and it occupies the CPU. Task sleep (`slp_tsk`) is not used.

---

### fdc_reset

```c
int fdc_reset(void);
```

**Summary:** Resets the FDC and sets operating parameters with the specify command.

**Arguments:** None

**Return value:** Always `0`

**Processing:**

1. Disable interrupts (`ccli()`)
2. Clear `fdc_motor` and `fdc_goal` to 0
3. Output 0 to the DOR register (FDC reset)
4. Output `ENABLE_IF` (`0x0c`) to the DOR register (release reset, enable DMA/interrupts)
5. Enable interrupts (`csti()`)
6. Wait for the reset-completion interrupt with `fdc_sleep()`
7. Start the motor
8. Output the specify command: `FDC_SPECIFY`, `SPEC_1` (`0xcf`), `SPEC_2` (`0x10`)
9. Clear `fdc_need_reset` to 0

**Caller:** Called manually (at initialization)

**Notes:**
- Because it uses `ccli()`/`csti()`, it can only be executed in Ring 0.

---

### fdc_sense_result

```c
int fdc_sense_result(void);
```

**Summary:** Reads the result bytes of the sense interrupt status.

**Arguments:** None

**Return value:**

| Value | Description |
|------|------|
| `0` | Success |
| `-1` | Error |

**Processing:**

1. Loop up to `MAX_RESULTS` times:
   - Read the status register and check `MASTER | DIRECTION | CTL_BUSY`
   - If it equals `CTL_ACCEPTING`, return 0 as complete
   - Read a result byte from the data register (discarded)
   - Short delay
2. If the loop count is exceeded, return -1

**Caller:** `fdc_sense()`

---

### fdc_sense

```c
int fdc_sense(void);
```

**Summary:** Issues the sense interrupt status command and reads the result.

**Arguments:** None

**Return value:** The return value of `fdc_sense_result()` (0 = success, -1 = error)

**Processing:**

1. Output the command with `fdc_out(FDC_SENSE)`
2. Read the result with `fdc_sense_result()`

**Callers:** `fdc_recalibrate()`, `fdc_seek()`

---

### fdc_recalibrate

```c
void fdc_recalibrate(void);
```

**Summary:** Moves the head to cylinder 0 (recalibrate).

**Arguments:** None

**Return value:** None

**Processing:**

1. Output the recalibrate command with `fdc_out(FDC_RECALIBRATE)`
2. Specify drive A: with `fdc_out(0)`
3. Wait for the interrupt with `fdc_sleep()`
4. Check the status with `fdc_sense()`

**Caller:** `fdc_rw()` (on seek failure)

---

### fdc_seek

```c
int fdc_seek(int cyl, int head, int sect);
```

**Summary:** Seeks the head to the specified cylinder.

**Arguments:**

| Parameter | Type | Description |
|------------|------|------|
| `cyl` | `int` | Target cylinder number (0-79) |
| `head` | `int` | Head number (0-1) (currently unused) |
| `sect` | `int` | Sector number (1-18) (currently unused) |

**Return value:** The return value of `fdc_sense()`

**Processing:**

1. Start the motor with `fdc_start_motor()`
2. Confirm the FDC is ready with `fdc_ready()`
3. Output the seek command: `FDC_SEEK`, drive 0, cylinder number
4. Wait for the interrupt with `fdc_sleep()`
5. Check the status with `fdc_sense()`

**Caller:** `fdc_rw()`

**Notes:**
- The `head` parameter is not used when outputting the command; drive 0 is always specified.

---

### fdc_ready

```c
int fdc_ready(void);
```

**Summary:** Polls until the FDC is no longer busy.

**Arguments:** None

**Return value:**

| Value | Description |
|------|------|
| `0` | FDC ready |
| `-1` | Timeout |

**Processing:**

1. Loop up to `MAX_RETRY` (5) times:
   - Read the status register and check the `CTL_BUSY` bit
   - If not busy, return 0
   - If busy, retry after a short delay

**Caller:** `fdc_seek()`

---

### fdc_start_motor

```c
void fdc_start_motor(void);
```

**Summary:** Starts the motor of drive A:.

**Arguments:** None

**Return value:** None

**Processing:**

1. Output `0x1c` to the DOR register (`IO_FDC_DOR`) (motor A on, DMA enabled, reset released, drive A selected)

**Callers:** `fdc_rw()`, `fdc_seek()`, `fdc_reset()`

---

### fdc_stop_motor

```c
void fdc_stop_motor(void);
```

**Summary:** Stops the motor of drive A:.

**Arguments:** None

**Return value:** None

**Processing:**

1. Output `0x0c` to the DOR register (`IO_FDC_DOR`) (motor A off, DMA enabled, reset released)

**Caller:** Currently unused

---

### dma_setup

```c
void dma_setup(unsigned long addr, int mode);
```

**Summary:** Sets up ISA DMA channel 2 for a 512-byte transfer.

**Arguments:**

| Parameter | Type | Description |
|------------|------|------|
| `addr` | `unsigned long` | Physical address of the transfer buffer |
| `mode` | `int` | DMA mode (`DMA_READ` = 0x46 or `DMA_WRITE` = 0x4a) |

**Return value:** None

**Processing:**

1. Disable interrupts (`ccli()`)
2. Output the mode to the flip-flop clear (`IO_DMA_STAT2`)
3. Output the mode to the mode register (`IO_DMA_STAT1`)
4. Output the lower 8 bits to the address register (`IO_DMA_ADDR`)
5. Output the upper 8 bits (bits 8-15) to the address register
6. Output bits 16-19 to the page register (`IO_DMA_TOP`)
7. Output the lower 8 bits of (512 - 1) to the count register (`IO_DMA_COUNT`)
8. Output the upper 8 bits of (512 - 1) to the count register
9. Enable interrupts (`csti()`)
10. Output 2 to the mask register (`IO_DMA_INIT`) (unmask channel 2)

**Caller:** `fdc_rw()`

**Notes:**
- ISA DMA cannot cross a 16MB boundary. The buffer address is assumed to be 0x10000 (`FDC_BUFFER`).
- Because it uses `ccli()`/`csti()`, it can only be executed in Ring 0.

## Supplementary Notes

- Capacity of a 3.5-inch 1.44MB floppy: 80 cylinders x 2 heads x 18 sectors x 512 bytes = 1,474,560 bytes
- The `fdc_wriet` macro has a typo (`fdc_write` is the correct spelling).
- The waiting scheme via `fdc_sleep`/`fdc_intr` is busy-waiting; ideally, semaphore- or sleep-based waiting would be preferable.
- Many debug printk calls remain, and it is incomplete as production code.
