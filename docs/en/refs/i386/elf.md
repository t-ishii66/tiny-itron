# elf.md

Target file: `i386/elf.c`

## Overview

An ELF (Executable and Linkable Format) binary loader. It is a build tool that runs on the host, not code of the kernel itself. It extracts segments from the ELF-format kernel binary output by the linker based on the program headers, and outputs them as a flat binary (a raw memory image).

It concatenates the code segment (PF_R|PF_X) and the data segment (PF_R|PF_W) into a contiguous binary, producing a kernel image that can be loaded by QEMU.

## Constants and Macros

### ELF Standard Constants (elf.h)

| Constant | Description |
|------|------|
| `PT_LOAD` | Loadable segment. Indicates a segment that is placed in memory |
| `PF_R` | Readable flag |
| `PF_W` | Writable flag |
| `PF_X` | Executable flag |

## Structures and Types

### Elf32_Ehdr (elf.h)

The ELF header. It is placed at the start of the file and contains the offset of the program header table (`e_phoff`), the number of entries (`e_phnum`), and the entry size (`e_phentsize`).

### Elf32_Phdr (elf.h)

The program header. Describes each segment's type (`p_type`), flags (`p_flags`), virtual address (`p_vaddr`), file offset (`p_offset`), file size (`p_filesz`), and memory size (`p_memsz`).

## Global Variables

| Variable name | Type | Size | Description |
|--------|------|--------|------|
| `buf[640000]` | `char` | 640KB | Read buffer for segment data. The kernel size is limited to 640KB or less |

## Function Reference

### write_space

```c
void write_space(int fd_d, int len);
```

**Summary:** Writes padding (a blank region) of the specified number of bytes to the output file.

**Arguments:**

| Parameter | Type | Description |
|------------|------|------|
| `fd_d` | `int` | Output file descriptor |
| `len` | `int` | Number of padding bytes |

**Return value:** None

**Processing:**

1. Advance the output file offset by `len - 1` bytes with `lseek(fd_d, len - 1, SEEK_CUR)`
2. Write 1 byte with `writen(fd_d, buf, 1)` (to fix the file size)
3. Display the padding size in debug output

**Caller:** `elf()`

**Notes:**
- Creates a "holey" file via `lseek` + a 1-byte write. If the file system supports sparse files, the actual size on disk will be smaller.
- The local variable `buf[2]` shadows the global `buf` (one uninitialized byte is written).

---

### elf

```c
void elf(int fd_s, int fd_d, Elf32_Word p_type, Elf32_Word p_flags,
         Elf32_Addr* addr, int* size, int flag);
```

**Summary:** Searches the ELF file for a segment with the specified type and flags, and outputs it as a flat binary.

**Arguments:**

| Parameter | Type | Description |
|------------|------|------|
| `fd_s` | `int` | File descriptor of the input ELF file |
| `fd_d` | `int` | File descriptor of the output flat binary |
| `p_type` | `Elf32_Word` | Segment type to search for (`PT_LOAD`) |
| `p_flags` | `Elf32_Word` | Segment flags to search for (`PF_R|PF_X` or `PF_R|PF_W`) |
| `addr` | `Elf32_Addr*` | [in/out] Virtual address of the previously output segment / virtual address of the matched segment |
| `size` | `int*` | [in/out] Memory size of the previously output segment / memory size of the matched segment |
| `flag` | `int` | 0 = first segment (no padding), 1 = insert padding |

**Return value:** None

**Processing:**

1. Rewind the input file to the beginning
2. Read the ELF header (`Elf32_Ehdr`)
3. Seek to the program header table and read all program headers
4. Display debug information for all program headers (type, flags, virtual address, memory size, file size, offset)
5. Search for a segment whose `p_type` and `p_flags` match:
   - Matches on an exact match, or also when `p_flags` is `PF_R|PF_X` and the actual flags are `PF_R|PF_W|PF_X`
6. For the matched segment:
   - If `flag == 1`: pad the gap from the end of the previous segment with `write_space()`
   - Read the segment data (`readn`) and write it to the output file (`writen`)
   - Update `addr` and `size`

**Caller:** `main()`

**Notes:**
- There is special logic that also accepts `PF_R|PF_W|PF_X` when matching `PF_R|PF_X` (code). This is to handle cases where some linkers also attach the writable flag to executable code.
- Only the first matched segment is processed (it exits with `break`).
- `e_ph[32]` is declared `static`, so its data is retained across multiple calls.

---

### main

```c
int main(int argc, char* argv[]);
```

**Summary:** Extracts the code and data segments from the ELF file specified on the command line, and outputs a flat binary.

**Arguments:**

| Parameter | Type | Description |
|------------|------|------|
| `argc` | `int` | Number of command-line arguments |
| `argv` | `char*[]` | Command-line argument array. `argv[1]` = input ELF, `argv[2]` = output binary |

**Return value:** None (terminates with `exit()`)

**Processing:**

1. If there are fewer than 3 arguments, exit with an error
2. Open the input file (`argv[1]`) and the output file (`argv[2]`)
3. First `elf()` call: extract `PT_LOAD` + `PF_R|PF_X` (code segment) (flag=0: no padding)
4. Second `elf()` call: extract `PT_LOAD` + `PF_R|PF_W` (data segment) (flag=1: with padding)
5. Terminate with `exit(0)`

**Caller:** Build system (Makefile)

**Notes:**
- Usage: `elf <input ELF file> <output binary file>`
- The code segment is output first, followed by the data segment with a gap (padding) in between.
- The output file is opened with `O_RDWR | O_CREAT`, but the permission mode argument is omitted.

---

### readn

```c
int readn(int fd, char* buf, int len);
```

**Summary:** Reads the specified number of bytes completely. Repeats partial `read()` calls to read all bytes.

**Arguments:**

| Parameter | Type | Description |
|------------|------|------|
| `fd` | `int` | File descriptor |
| `buf` | `char*` | Read buffer |
| `len` | `int` | Number of bytes to read |

**Return value:**

| Value | Description |
|------|------|
| `-1` | Error |
| (none) | On success there is no return statement (undefined behavior) |

**Processing:**

1. Loop while `len > 0`:
   - Partially read with `read(fd, buf, len)`
   - On error (ret < 0), return -1
   - Update the buffer pointer and remaining byte count

**Caller:** `elf()`

**Notes:**
- There is no explicit return statement on success. This is compiler-dependent undefined behavior.
- There is no handling for when `read()` returns 0 (EOF), which may cause an infinite loop.

---

### writen

```c
int writen(int fd, char* buf, int len);
```

**Summary:** Writes the specified number of bytes completely. Repeats partial `write()` calls to write all bytes.

**Arguments:**

| Parameter | Type | Description |
|------------|------|------|
| `fd` | `int` | File descriptor |
| `buf` | `char*` | Write buffer |
| `len` | `int` | Number of bytes to write |

**Return value:**

| Value | Description |
|------|------|
| `-1` | Error |
| (none) | On success there is no return statement (undefined behavior) |

**Processing:**

1. Loop while `len > 0`:
   - Partially write with `write(fd, buf, len)`
   - On error (ret < 0), return -1
   - Update the buffer pointer and remaining byte count

**Callers:** `elf()`, `write_space()`

**Notes:**
- As with `readn()`, there is no return statement on success.

## Supplementary Notes

### Build Flow

```
kernel.elf (linker output)
  → elf kernel.elf kernel (run this tool)
    → kernel (flat binary)
      → loaded into QEMU
```

### ELF Segment Layout

A typical kernel ELF file has the following PT_LOAD segments:

| Segment | Flags | Contents |
|-----------|--------|------|
| Code | `PF_R\|PF_X` | .text section (executable code) |
| Data | `PF_R\|PF_W` | .data / .bss sections (initialized/uninitialized data) |

### Structure of the Output Binary

```
+------------------+ virtual address (code)
| code segment     |
+------------------+
| padding          | (fills the virtual address gap)
+------------------+ virtual address (data)
| data segment     |
+------------------+
```

- The gap between code and data is zero-filled (lseek) by `write_space()`
- The output binary is a flat image that directly reflects the in-memory layout

### Known Issues

- `readn()` / `writen()` have no return statement on success
- The permission mode argument is missing when `open()` is used with `O_CREAT`
- There is a 640KB buffer size limit, so kernel sizes larger than that cannot be handled
- The code was written with reference to `build_boot2.c` from the b-free project
