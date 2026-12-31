/* Linker script for OpenHW CVA6 (cv32a65x) executing from 64 KB AXI4 LSRAM
 * (PF_SRAM_AHBL_AXI_C0 at 0x8000_0000 .. 0x8000_FFFF).
 *
 * Guarantees:
 *   - _start         is placed at 0x8000_0000 (boot_addr_i)
 *   - __vector_table is placed at 0x8000_0100 (256-byte aligned as required
 *                    by CVA6 csr_regfile.sv in Vectored mtvec mode)
 */

OUTPUT_ARCH("riscv")
ENTRY(_start)

MEMORY
{
    /* 64 KB LSRAM (0x8000_0000..0x8000_FFFF):
     *   0x8000_0000..0x8000_FDFF (63.5 KB) : Code, data, heap & stack
     *   0x8000_FE00..0x8000_FEFF ( 256 B ) : Benchmark mailbox (BENCHMARK_MAILBOX_ADDR)
     *   0x8000_FF00..0x8000_FFFF ( 256 B ) : Self-test mailbox (SELFTEST_MAILBOX_ADDR)
     */
    ram (rwx) : ORIGIN = 0x80000000, LENGTH = 0xFE00
}

STACK_SIZE = DEFINED(STACK_SIZE) ? STACK_SIZE : 4K;
HEAP_SIZE  = DEFINED(HEAP_SIZE)  ? HEAP_SIZE  : 2K;

SECTIONS
{
    .entry ORIGIN(ram) : ALIGN(0x10)
    {
        KEEP(*(SORT_NONE(.entry)))
    } > ram

    .vectors : ALIGN(0x100)
    {
        KEEP(*(SORT_NONE(.vectors)))
        ASSERT((__vector_table_end - __vector_table) == 0x80, "CV32A65X __vector_table must be 128 bytes (32 x 4B)");
        ASSERT((__vector_table & 0xFF) == 0, "CV32A65X __vector_table must be 256-byte aligned for CVA6 vectored mtvec");
        . = ALIGN(0x10);
    } > ram

    .text : ALIGN(0x10)
    {
        *(.text .text.* .gnu.linkonce.t.*)
        *(.plt)
        . = ALIGN(0x10);

        KEEP(*crtbegin.o(.ctors))
        KEEP(*(EXCLUDE_FILE(*crtend.o) .ctors))
        KEEP(*(SORT(.ctors.*)))
        KEEP(*crtend.o(.ctors))
        KEEP(*crtbegin.o(.dtors))
        KEEP(*(EXCLUDE_FILE(*crtend.o) .dtors))
        KEEP(*(SORT(.dtors.*)))
        KEEP(*crtend.o(.dtors))

        *(.rodata .rodata.* .gnu.linkonce.r.*)
        *(.gcc_except_table)
        *(.eh_frame_hdr)
        *(.eh_frame)

        KEEP(*(.init))
        KEEP(*(.fini))

        PROVIDE_HIDDEN(__preinit_array_start = .);
        KEEP(*(.preinit_array))
        PROVIDE_HIDDEN(__preinit_array_end = .);
        PROVIDE_HIDDEN(__init_array_start = .);
        KEEP(*(SORT(.init_array.*)))
        KEEP(*(.init_array))
        PROVIDE_HIDDEN(__init_array_end = .);
        PROVIDE_HIDDEN(__fini_array_start = .);
        KEEP(*(.fini_array))
        KEEP(*(SORT(.fini_array.*)))
        PROVIDE_HIDDEN(__fini_array_end = .);
        . = ALIGN(0x10);
    } > ram

    .sdata : ALIGN(0x10)
    {
        __sdata_load = LOADADDR(.sdata);
        __sdata_start = .;
        PROVIDE(__global_pointer$ = . + 0x800);
        *(.srodata.cst16) *(.srodata.cst8) *(.srodata.cst4) *(.srodata.cst2)
        *(.srodata*)
        *(.sdata .sdata.* .gnu.linkonce.s.*)
        . = ALIGN(0x10);
        __sdata_end = .;
    } > ram

    .data : ALIGN(0x10)
    {
        __data_load = LOADADDR(.data);
        __data_start = .;
        *(.got.plt) *(.got)
        *(.shdata)
        *(.data .data.* .gnu.linkonce.d.*)
        . = ALIGN(0x10);
        __data_end = .;
    } > ram

    .sbss (NOLOAD) : ALIGN(0x10)
    {
        __sbss_start = .;
        *(.sbss .sbss.* .gnu.linkonce.sb.*)
        *(.scommon)
        . = ALIGN(0x10);
        __sbss_end = .;
    } > ram

    .bss (NOLOAD) : ALIGN(0x10)
    {
        __bss_start = .;
        *(.shbss)
        *(.bss .bss.* .gnu.linkonce.b.*)
        *(COMMON)
        . = ALIGN(0x10);
        __bss_end = .;
    } > ram

    _end = .;

    .heap (NOLOAD) : ALIGN(0x10)
    {
        __heap_start = .;
        . += HEAP_SIZE;
        __heap_end = .;
        . = ALIGN(0x10);
        _heap_end = __heap_end;
    } > ram

    .stack (NOLOAD) : ALIGN(0x10)
    {
        __stack_bottom = .;
        . += STACK_SIZE;
        . = ALIGN(0x10);
        __stack_top = .;
        ASSERT(__stack_top <= 0x8000FE00, "Stack overlaps hardware mailbox region at 0x8000_FE00");
    } > ram
}
