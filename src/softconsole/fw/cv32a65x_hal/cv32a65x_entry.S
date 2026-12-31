/* OpenHW CVA6 (cv32a65x) Reset Entry, 256-Byte Aligned 32-Slot Vector Table,
 * Trap Context Save/Restore, and C Runtime (.sdata/.data/.bss) Startup.
 *
 * Memory map when linked at 0x8000_0000:
 *   0x8000_0000 .. 0x8000_00FF : .entry (_start & early reset setup)
 *   0x8000_0100 .. 0x8000_017F : .vectors (__vector_table, 32 x 4B, 256B aligned)
 *   0x8000_0180 ..             : .text (trap trampolines, C runtime init, app)
 *
 * Define CV32A65X_DIRECT_TRAP_MODE in compiler/assembler flags to boot in
 * single-entry direct trap mode (mtvec.MODE = 0) instead of vectored mode (1).
 */
#ifndef CV32A65X_ENTRY_S
#define CV32A65X_ENTRY_S

#define REGBYTES          4
#define TRAP_FRAME_WORDS  32
#define TRAP_FRAME_BYTES  (TRAP_FRAME_WORDS * REGBYTES)

#ifdef CV32A65X_DIRECT_TRAP_MODE
#define MTVEC_INIT_MODE   0
#else
#define MTVEC_INIT_MODE   1
#endif

/* Save integer registers x1, x3..x31 plus mepc & mstatus (128B = 16B aligned) */
.macro STORE_CONTEXT
    addi sp, sp, -TRAP_FRAME_BYTES
    sw   x1,   0 * REGBYTES(sp)
    sw   x3,   1 * REGBYTES(sp)
    sw   x4,   2 * REGBYTES(sp)
    sw   x5,   3 * REGBYTES(sp)
    sw   x6,   4 * REGBYTES(sp)
    sw   x7,   5 * REGBYTES(sp)
    sw   x8,   6 * REGBYTES(sp)
    sw   x9,   7 * REGBYTES(sp)
    sw   x10,  8 * REGBYTES(sp)
    sw   x11,  9 * REGBYTES(sp)
    sw   x12, 10 * REGBYTES(sp)
    sw   x13, 11 * REGBYTES(sp)
    sw   x14, 12 * REGBYTES(sp)
    sw   x15, 13 * REGBYTES(sp)
    sw   x16, 14 * REGBYTES(sp)
    sw   x17, 15 * REGBYTES(sp)
    sw   x18, 16 * REGBYTES(sp)
    sw   x19, 17 * REGBYTES(sp)
    sw   x20, 18 * REGBYTES(sp)
    sw   x21, 19 * REGBYTES(sp)
    sw   x22, 20 * REGBYTES(sp)
    sw   x23, 21 * REGBYTES(sp)
    sw   x24, 22 * REGBYTES(sp)
    sw   x25, 23 * REGBYTES(sp)
    sw   x26, 24 * REGBYTES(sp)
    sw   x27, 25 * REGBYTES(sp)
    sw   x28, 26 * REGBYTES(sp)
    sw   x29, 27 * REGBYTES(sp)
    sw   x30, 28 * REGBYTES(sp)
    sw   x31, 29 * REGBYTES(sp)
    csrr t0,  mepc
    csrr t1,  mstatus
    sw   t0,  30 * REGBYTES(sp)
    sw   t1,  31 * REGBYTES(sp)
.endm

.macro RESTORE_CONTEXT
    lw   t0,  30 * REGBYTES(sp)
    lw   t1,  31 * REGBYTES(sp)
    csrw mepc,    t0
    csrw mstatus, t1
    lw   x1,   0 * REGBYTES(sp)
    lw   x3,   1 * REGBYTES(sp)
    lw   x4,   2 * REGBYTES(sp)
    lw   x5,   3 * REGBYTES(sp)
    lw   x6,   4 * REGBYTES(sp)
    lw   x7,   5 * REGBYTES(sp)
    lw   x8,   6 * REGBYTES(sp)
    lw   x9,   7 * REGBYTES(sp)
    lw   x10,  8 * REGBYTES(sp)
    lw   x11,  9 * REGBYTES(sp)
    lw   x12, 10 * REGBYTES(sp)
    lw   x13, 11 * REGBYTES(sp)
    lw   x14, 12 * REGBYTES(sp)
    lw   x15, 13 * REGBYTES(sp)
    lw   x16, 14 * REGBYTES(sp)
    lw   x17, 15 * REGBYTES(sp)
    lw   x18, 16 * REGBYTES(sp)
    lw   x19, 17 * REGBYTES(sp)
    lw   x20, 18 * REGBYTES(sp)
    lw   x21, 19 * REGBYTES(sp)
    lw   x22, 20 * REGBYTES(sp)
    lw   x23, 21 * REGBYTES(sp)
    lw   x24, 22 * REGBYTES(sp)
    lw   x25, 23 * REGBYTES(sp)
    lw   x26, 24 * REGBYTES(sp)
    lw   x27, 25 * REGBYTES(sp)
    lw   x28, 26 * REGBYTES(sp)
    lw   x29, 27 * REGBYTES(sp)
    lw   x30, 28 * REGBYTES(sp)
    lw   x31, 29 * REGBYTES(sp)
    addi sp, sp, TRAP_FRAME_BYTES
    mret
.endm

/* ============================================================================
 * 1. Reset Entry Section (.entry @ 0x8000_0000)
 * ========================================================================== */
    .section .entry, "ax"
    .globl _start
    .type  _start, @function
_start:
    .option push
    .option norelax
    /* Mask interrupts during early startup */
    csrwi mstatus, 0
    csrwi mie, 0

    /* Initialize global pointer and stack pointer */
    la    gp, __global_pointer$
    la    sp, __stack_top

    /* Program 256-byte aligned vector table base + mode into mtvec */
    la    t0, __vector_table
    ori   t0, t0, MTVEC_INIT_MODE
    csrw  mtvec, t0
    .option pop

    j     _crt0_init

/* ============================================================================
 * 2. 256-Byte Aligned 32-Entry Trap Vector Table (.vectors @ +0x100)
 *    Enforced .option norvc so every slot is strictly 4 bytes (128 bytes total)
 * ========================================================================== */
    .section .vectors, "ax"
    .balign 256
    .globl __vector_table
    .type  __vector_table, @function
__vector_table:
    .option push
    .option norvc
    .option norelax
    j generic_trap_entry        /* 00 (+0x00): Synchronous Exceptions / Direct Mode */
    j vector_reserved_entry     /* 01 (+0x04): Reserved / Supervisor Software */
    j vector_reserved_entry     /* 02 (+0x08): Reserved */
    j vector_sw_trap_entry      /* 03 (+0x0C): Machine Software Interrupt (MSIP) */
    j vector_reserved_entry     /* 04 (+0x10): Reserved */
    j vector_reserved_entry     /* 05 (+0x14): Reserved / Supervisor Timer */
    j vector_reserved_entry     /* 06 (+0x18): Reserved */
    j vector_tmr_trap_entry     /* 07 (+0x1C): Machine Timer Interrupt    (MTIP) */
    j vector_reserved_entry     /* 08 (+0x20): Reserved */
    j vector_reserved_entry     /* 09 (+0x24): Reserved / Supervisor External */
    j vector_reserved_entry     /* 10 (+0x28): Reserved */
    j vector_ext_trap_entry     /* 11 (+0x2C): Machine External Interrupt (MEIP) */
    j vector_reserved_entry     /* 12 (+0x30): Reserved */
    j vector_reserved_entry     /* 13 (+0x34): Reserved */
    j vector_reserved_entry     /* 14 (+0x38): Reserved */
    j vector_reserved_entry     /* 15 (+0x3C): Reserved */
    j vector_reserved_entry     /* 16 (+0x40): Reserved */
    j vector_reserved_entry     /* 17 (+0x44): Reserved */
    j vector_reserved_entry     /* 18 (+0x48): Reserved */
    j vector_reserved_entry     /* 19 (+0x4C): Reserved */
    j vector_reserved_entry     /* 20 (+0x50): Reserved */
    j vector_reserved_entry     /* 21 (+0x54): Reserved */
    j vector_reserved_entry     /* 22 (+0x58): Reserved */
    j vector_reserved_entry     /* 23 (+0x5C): Reserved */
    j vector_reserved_entry     /* 24 (+0x60): Reserved */
    j vector_reserved_entry     /* 25 (+0x64): Reserved */
    j vector_reserved_entry     /* 26 (+0x68): Reserved */
    j vector_reserved_entry     /* 27 (+0x6C): Reserved */
    j vector_reserved_entry     /* 28 (+0x70): Reserved */
    j vector_reserved_entry     /* 29 (+0x74): Reserved */
    j vector_reserved_entry     /* 30 (+0x78): Reserved */
    j vector_reserved_entry     /* 31 (+0x7C): Reserved */
    .option pop
    .globl __vector_table_end
__vector_table_end:

/* ============================================================================
 * 3. Trap Trampolines & C Runtime Initialization (.text)
 * ========================================================================== */
    .section .text, "ax"
    .balign 4

generic_trap_entry:
    STORE_CONTEXT
    csrr a0, mcause
    csrr a1, mepc
    csrr a2, mtval
    jal  handle_trap
    /* Allow handle_trap / Exception_Handler to return an updated mepc in a0 */
    sw   a0, 30 * REGBYTES(sp)
    j    trap_common_exit

vector_sw_trap_entry:
    STORE_CONTEXT
    jal  handle_m_soft_interrupt
    j    trap_common_exit

vector_tmr_trap_entry:
    STORE_CONTEXT
    jal  handle_m_timer_interrupt
    j    trap_common_exit

vector_ext_trap_entry:
    STORE_CONTEXT
    jal  External_IRQHandler
    j    trap_common_exit

vector_reserved_entry:
    STORE_CONTEXT
    jal  Reserved_IRQHandler
    j    trap_common_exit

trap_common_exit:
    RESTORE_CONTEXT

/* C Runtime initialization (.sdata, .data, .sbss, .bss, .heap) */
_crt0_init:
    la   a4, __sdata_load
    la   a5, __sdata_start
    la   a6, __sdata_end
    beq  a4, a5, 1f
    beq  a5, a6, 1f
    call _crt0_block_copy
1:
    la   a4, __data_load
    la   a5, __data_start
    la   a6, __data_end
    beq  a4, a5, 2f
    beq  a5, a6, 2f
    call _crt0_block_copy
2:
    la   a5, __sbss_start
    la   a6, __sbss_end
    beq  a5, a6, 3f
    call _crt0_zero_block
3:
    la   a5, __bss_start
    la   a6, __bss_end
    beq  a5, a6, 4f
    call _crt0_zero_block
4:
    la   a5, __heap_start
    la   a6, __heap_end
    beq  a5, a6, 5f
    call _crt0_zero_block
5:
    /* Enable hardware cycle, instret, and Zihpm counters (mcountinhibit = 0) */
    csrwi 0x320, 0
    la   ra, _start
    j    _init

_crt0_zero_block:
    bgeu a5, a6, 2f
1:
    sw   x0, 0(a5)
    addi a5, a5, 4
    bltu a5, a6, 1b
2:
    ret

_crt0_block_copy:
    bgeu a5, a6, 2f
1:
    lw   a7, 0(a4)
    sw   a7, 0(a5)
    addi a4, a4, 4
    addi a5, a5, 4
    bltu a5, a6, 1b
2:
    ret

#endif /* CV32A65X_ENTRY_S */
