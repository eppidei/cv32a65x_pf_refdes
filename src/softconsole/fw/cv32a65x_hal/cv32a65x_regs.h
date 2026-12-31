/* RISC-V RV32 & OpenHW CVA6 (cv32a65x) CSR definitions, trap cause encodings,
 * Zihpm performance event IDs, and CSR helper intrinsics.
 */
#ifndef CV32A65X_REGS_H
#define CV32A65X_REGS_H

#ifdef __cplusplus
extern "C" {
#endif

/* mstatus bit masks */
#define MSTATUS_UIE             0x00000001UL
#define MSTATUS_SIE             0x00000002UL
#define MSTATUS_HIE             0x00000004UL
#define MSTATUS_MIE             0x00000008UL
#define MSTATUS_UPIE            0x00000010UL
#define MSTATUS_SPIE            0x00000020UL
#define MSTATUS_HPIE            0x00000040UL
#define MSTATUS_MPIE            0x00000080UL
#define MSTATUS_SPP             0x00000100UL
#define MSTATUS_HPP             0x00000600UL
#define MSTATUS_MPP             0x00001800UL
#define MSTATUS_FS              0x00006000UL
#define MSTATUS_XS              0x00018000UL
#define MSTATUS_MPRV            0x00020000UL
#define MSTATUS_SUM             0x00040000UL
#define MSTATUS_MXR             0x00080000UL
#define MSTATUS_TVM             0x00100000UL
#define MSTATUS_TW              0x00200000UL
#define MSTATUS_TSR             0x00400000UL
#define MSTATUS32_SD            0x80000000UL

/* mcause masks */
#define MCAUSE32_CAUSE          0x7FFFFFFFUL
#define MCAUSE32_INT            0x80000000UL
#define MCAUSE_INT              MCAUSE32_INT
#define MCAUSE_CAUSE            MCAUSE32_CAUSE

/* Standard RISC-V interrupt cause numbers */
#define IRQ_S_SOFT              1U
#define IRQ_H_SOFT              2U
#define IRQ_M_SOFT              3U
#define IRQ_S_TIMER             5U
#define IRQ_H_TIMER             6U
#define IRQ_M_TIMER             7U
#define IRQ_S_EXT               9U
#define IRQ_H_EXT               10U
#define IRQ_M_EXT               11U

/* Standard RISC-V synchronous exception cause numbers */
#define EXC_INSTR_MISALIGNED    0U
#define EXC_INSTR_ACCESS_FAULT  1U
#define EXC_ILLEGAL_INSTR       2U
#define EXC_BREAKPOINT          3U
#define EXC_LOAD_MISALIGNED     4U
#define EXC_LOAD_ACCESS_FAULT   5U
#define EXC_STORE_MISALIGNED    6U
#define EXC_STORE_ACCESS_FAULT  7U
#define EXC_ECALL_FROM_U        8U
#define EXC_ECALL_FROM_S        9U
#define EXC_ECALL_FROM_M        11U

/* mip / mie bit masks */
#define MIP_SSIP                (1UL << IRQ_S_SOFT)
#define MIP_HSIP                (1UL << IRQ_H_SOFT)
#define MIP_MSIP                (1UL << IRQ_M_SOFT)
#define MIP_STIP                (1UL << IRQ_S_TIMER)
#define MIP_HTIP                (1UL << IRQ_H_TIMER)
#define MIP_MTIP                (1UL << IRQ_M_TIMER)
#define MIP_SEIP                (1UL << IRQ_S_EXT)
#define MIP_HEIP                (1UL << IRQ_H_EXT)
#define MIP_MEIP                (1UL << IRQ_M_EXT)

/* OpenHW CVA6 (cv32a65x) expected identification CSR values */
#define CVA6_MVENDORID_EXPECTED     0x00000602UL /* OpenHW Group */
#define CVA6_MARCHID_EXPECTED       0x00000003UL /* Ariane / CVA6 */
#define CVA6_MIMPID_EXPECTED        0x00000000UL
#define CVA6_MISA_EXPECTED          0x40001106UL /* RV32 (MXL=1) + I + M + C + B */

/* CVA6 mtvec alignment & mode masks (csr_regfile.sv):
 *   - Vectored mode (bit 0 == 1) requires 256-byte alignment (bits [7:1] == 0)
 *   - Direct mode   (bit 0 == 0) requires 4-byte alignment   (bits [1:0] == 0)
 */
#define CV32A65X_MTVEC_VECTOR_MASK  0xFFFFFF00UL
#define CV32A65X_MTVEC_DIRECT_MASK  0xFFFFFFFCUL
#define CV32A65X_MTVEC_MODE_MASK    0x00000003UL
#define CV32A65X_MTVEC_MODE_DIRECT  0x00000000UL
#define CV32A65X_MTVEC_MODE_VECTOR  0x00000001UL

#define MTVEC_BASE_ADDR_MASK        CV32A65X_MTVEC_VECTOR_MASK

/* CVA6 mcountinhibit (0x320) bit masks (MHPMCounterNum = 6 -> counters 3..8) */
#define CV32A65X_MCOUNTINHIBIT_CY   (1UL << 0U)
#define CV32A65X_MCOUNTINHIBIT_IR   (1UL << 2U)
#define CV32A65X_MCOUNTINHIBIT_HPM3 (1UL << 3U)
#define CV32A65X_MCOUNTINHIBIT_HPM4 (1UL << 4U)
#define CV32A65X_MCOUNTINHIBIT_HPM5 (1UL << 5U)
#define CV32A65X_MCOUNTINHIBIT_HPM6 (1UL << 6U)
#define CV32A65X_MCOUNTINHIBIT_HPM7 (1UL << 7U)
#define CV32A65X_MCOUNTINHIBIT_HPM8 (1UL << 8U)

/* CVA6 Zihpm Event Selectors (perf_counters.sv, mhpmevent3..8 @ 0x323..0x328) */
#define CVA6_HPM_NONE               0UL
#define CVA6_HPM_L1_ICACHE_MISS     1UL
#define CVA6_HPM_L1_DCACHE_MISS     2UL
#define CVA6_HPM_ITLB_MISS          3UL
#define CVA6_HPM_DTLB_MISS          4UL
#define CVA6_HPM_LOAD_ACCESS        5UL  /* Committed LOAD instructions */
#define CVA6_HPM_STORE_ACCESS       6UL  /* Committed STORE instructions */
#define CVA6_HPM_EXCEPTION          7UL  /* Exceptions / Interrupt traps taken */
#define CVA6_HPM_ERET               8UL  /* Trap returns (MRET) */
#define CVA6_HPM_BRANCH_INSTR       9UL  /* Committed CTRL_FLOW instructions */
#define CVA6_HPM_BRANCH_MISPREDICT  10UL /* Resolved branch mispredictions */
#define CVA6_HPM_BRANCH_EXCEPTION   11UL /* Branch alignment exceptions */
#define CVA6_HPM_CALL               12UL /* Subroutine calls (rd == ra/t0) */
#define CVA6_HPM_RETURN             13UL /* Subroutine returns (jalr x0) */
#define CVA6_HPM_SB_FULL            14UL /* Scoreboard full cycles */
#define CVA6_HPM_IF_EMPTY           15UL /* Instruction fetch queue empty cycles */
#define CVA6_HPM_L1_ICACHE_ACCESS   16UL /* Frontend fetch requests */
#define CVA6_HPM_L1_DCACHE_ACCESS   17UL /* LSU memory requests */
#define CVA6_HPM_DCACHE_EVICT       18UL
#define CVA6_HPM_ITLB_FLUSH         19UL
#define CVA6_HPM_INT_INSTR          20UL /* Committed ALU + MULT instructions */
#define CVA6_HPM_FP_INSTR           21UL
#define CVA6_HPM_PIPELINE_STALL     22UL /* Issue-stage operand/hazard stalls */

#define PRV_M                       3U
#define DRAM_BASE                   0x80000000UL

#ifndef __ASSEMBLER__

#if defined(__GNUC__) || defined(__clang__)

#define read_csr(reg) ({ unsigned long __tmp; \
  __asm__ volatile ("csrr %0, " #reg : "=r"(__tmp)); \
  __tmp; })

#define write_csr(reg, val) ({ \
  __asm__ volatile ("csrw " #reg ", %0" :: "rK"(val)); })

#define swap_csr(reg, val) ({ unsigned long __tmp; \
  __asm__ volatile ("csrrw %0, " #reg ", %1" : "=r"(__tmp) : "rK"(val)); \
  __tmp; })

#define set_csr(reg, bit) ({ unsigned long __tmp; \
  __asm__ volatile ("csrrs %0, " #reg ", %1" : "=r"(__tmp) : "rK"(bit)); \
  __tmp; })

#define clear_csr(reg, bit) ({ unsigned long __tmp; \
  __asm__ volatile ("csrrc %0, " #reg ", %1" : "=r"(__tmp) : "rK"(bit)); \
  __tmp; })

static inline uint64_t CV32A65X_read_mcycle(void)
{
    uint32_t hi0, lo, hi1;
    do {
        hi0 = (uint32_t)read_csr(mcycleh);
        lo  = (uint32_t)read_csr(mcycle);
        hi1 = (uint32_t)read_csr(mcycleh);
    } while (hi0 != hi1);
    return (((uint64_t)hi1) << 32U) | (uint64_t)lo;
}

static inline uint64_t CV32A65X_read_minstret(void)
{
    uint32_t hi0, lo, hi1;
    do {
        hi0 = (uint32_t)read_csr(minstreth);
        lo  = (uint32_t)read_csr(minstret);
        hi1 = (uint32_t)read_csr(minstreth);
    } while (hi0 != hi1);
    return (((uint64_t)hi1) << 32U) | (uint64_t)lo;
}

static inline uint64_t CV32A65X_read_cycle_csr(void)
{
    uint32_t hi0, lo, hi1;
    do {
        hi0 = (uint32_t)read_csr(cycleh);
        lo  = (uint32_t)read_csr(cycle);
        hi1 = (uint32_t)read_csr(cycleh);
    } while (hi0 != hi1);
    return (((uint64_t)hi1) << 32U) | (uint64_t)lo;
}

static inline uint64_t CV32A65X_read_instret_csr(void)
{
    uint32_t hi0, lo, hi1;
    do {
        hi0 = (uint32_t)read_csr(instreth);
        lo  = (uint32_t)read_csr(instret);
        hi1 = (uint32_t)read_csr(instreth);
    } while (hi0 != hi1);
    return (((uint64_t)hi1) << 32U) | (uint64_t)lo;
}

#define CV32A65X_DEFINE_HPM_ACCESSORS(N) \
static inline uint64_t CV32A65X_read_mhpmcounter##N(void) \
{ \
    uint32_t hi0, lo, hi1; \
    do { \
        hi0 = (uint32_t)read_csr(mhpmcounter##N##h); \
        lo  = (uint32_t)read_csr(mhpmcounter##N); \
        hi1 = (uint32_t)read_csr(mhpmcounter##N##h); \
    } while (hi0 != hi1); \
    return (((uint64_t)hi1) << 32U) | (uint64_t)lo; \
} \
static inline void CV32A65X_write_mhpmcounter##N(uint64_t val) \
{ \
    write_csr(mhpmcounter##N, 0UL); \
    write_csr(mhpmcounter##N##h, (uint32_t)(val >> 32U)); \
    write_csr(mhpmcounter##N, (uint32_t)(val & 0xFFFFFFFFULL)); \
} \
static inline void CV32A65X_set_mhpmevent##N(uint32_t ev) \
{ \
    write_csr(mhpmevent##N, ev); \
}

CV32A65X_DEFINE_HPM_ACCESSORS(3)
CV32A65X_DEFINE_HPM_ACCESSORS(4)
CV32A65X_DEFINE_HPM_ACCESSORS(5)
CV32A65X_DEFINE_HPM_ACCESSORS(6)
CV32A65X_DEFINE_HPM_ACCESSORS(7)
CV32A65X_DEFINE_HPM_ACCESSORS(8)

static inline uint32_t CV32A65X_read_mcountinhibit(void)
{
    uint32_t val;
    __asm__ volatile ("csrr %0, 0x320" : "=r"(val));
    return val;
}

static inline void CV32A65X_write_mcountinhibit(uint32_t mask)
{
    __asm__ volatile ("csrw 0x320, %0" :: "rK"(mask));
}

#endif /* __GNUC__ || __clang__ */

#endif /* !__ASSEMBLER__ */

#ifdef __cplusplus
}
#endif

#endif /* CV32A65X_REGS_H */
