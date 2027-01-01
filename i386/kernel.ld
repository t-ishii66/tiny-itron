/* kernel.ld -- Linker script for the TinyITRON/386 kernel                 */
/*                                                                          */
/* The kernel is one ELF file (_kernel) linked to run at the addresses     */
/* where boot.s loads it.  `objcopy -O binary` turns it into the raw image */
/* (kernel) that is written to the floppy right after the boot sector.     */
/* boot.s copies that image to linear 0x3000, so the first byte of the     */
/* image must be the code linked at 0x3000: the .start section of start.s. */
/*                                                                          */
/*   0x3000  .start   start.s (entry for both CPUs, GDT, cpu_num)          */
/*           .text    C code                                               */
/*           .rodata  constant data (strings)                              */
/*           .data    initialised globals                                  */
/*           .bss     zero-initialised globals: NOT in the binary,         */
/*                    cleared by start.s between __bss_start/__bss_end      */

OUTPUT_FORMAT("elf32-i386")
ENTRY(start)

SECTIONS
{
    . = 0x3000;
    .start  : { *(.start) }
    .text   : { *(.text .text.*) }
    .rodata : { *(.rodata .rodata.*) }
    .data   : { *(.data .data.*) }

    /* .bss last: objcopy -O binary writes nothing after the last section */
    /* that has file contents, so putting .bss at the end keeps it out of */
    /* the image.                                                          */
    .bss    : {
        __bss_start = .;
        *(.bss .bss.*) *(COMMON)
        __bss_end = .;
    }

    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame) }
}
