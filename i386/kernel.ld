/* kernel.ld -- Linker script for the TinyITRON/386 kernel                 */
/*                                                                          */
/* The kernel is one ELF file (_kernel) linked to run at the addresses     */
/* where boot.s loads it.  `objcopy -O binary` turns it into the raw image */
/* (kernel) that is written to the floppy right after the boot sector.     */
/* boot.s copies that image to linear 0x3000, so the first byte of the     */
/* image must be the code linked at 0x3000: the .start section of start.s. */
/*                                                                          */
/*   0x3000  .start      start.s (entry for both CPUs, GDT, cpu_num)       */
/*           .text       kernel code                                       */
/*           .rodata     kernel constants (strings)                        */
/*           .data       kernel initialised globals                        */
/*   4K  __user_start  ── the pages ring 3 may touch (page.c) ───────────  */
/*           .user_text  user.o + libc.a code                              */
/*           .user_data  user.o + libc.a constants and initialised data    */
/*           .user_bss   user.o + libc.a zero data, the user stacks        */
/*   4K  __user_end    ────────────────────────────────────────────────── */
/*           .bss        kernel zero-initialised globals                   */
/*                                                                          */
/* .user_bss and .bss are NOT in the binary (no file contents, and nothing */
/* with contents follows them); start.s clears __bss_start..__bss_end.     */
/*                                                                          */
/* "User code" = kernel/user.c (inside libkernel.a) and all of lib/libc.a, */
/* selected by file name.  When an input section matches two rules, ld     */
/* uses the first, so the kernel rules that come before the user ones      */
/* exclude those files; the .user_bss rules come before .bss and win.      */

OUTPUT_FORMAT("elf32-i386")
ENTRY(start)

SECTIONS
{
    . = 0x3000;
    .start  : { *(.start) }
    .text   : { *(EXCLUDE_FILE(*libkernel.a:user.o *libc.a:*) .text .text.*) }
    .rodata : { *(EXCLUDE_FILE(*libkernel.a:user.o *libc.a:*) .rodata .rodata.*) }
    .data   : { *(EXCLUDE_FILE(*libkernel.a:user.o *libc.a:*) .data .data.*) }

    . = ALIGN(4096);
    __user_start = .;
    .user_text : { *libkernel.a:user.o(.text .text.*) *libc.a:*(.text .text.*) }
    .user_data : {
        *libkernel.a:user.o(.rodata .rodata.* .data .data.*)
        *libc.a:*(.rodata .rodata.* .data .data.*)
    }
    .user_bss  : {
        __bss_start = .;
        *libkernel.a:user.o(.bss .bss.* COMMON)
        *libc.a:*(.bss .bss.* COMMON)
        *(.bss.user_stack)              /* user_stack[] in proc.c */
    }
    . = ALIGN(4096);
    __user_end = .;

    .bss    : {
        *(.bss .bss.*) *(COMMON)
        __bss_end = .;
    }

    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame) }
}
