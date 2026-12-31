/* Portable binary-exact hardware instruction wrappers for OpenHW CVA6
 * (cv32a65x) extensions ratified after GCC 8.3.0:
 *   - Zba : sh1add, sh2add, sh3add
 *   - Zbb : andn, orn, xnor, clz, ctz, cpop, min, minu, max, maxu,
 *           sext.b, sext.h, zext.h, rol, ror, rori, orc.b, rev8
 *   - Zbc : clmul, clmulh, clmulr
 *   - Zbs : bclr, bclri, bext, bexti, binv, binvi, bset, bseti
 *   - Zcb : c.zext.b, c.sext.b, c.zext.h, c.sext.h, c.not, c.mul,
 *           c.lbu, c.lhu, c.lh, c.sb, c.sh
 *   - CV-X-IF (custom-3 0x7B example coprocessor):
 *           cus_nop, cus_add, cus_double_rs1, cus_acc_set, cus_acc_add,
 *           cus_acc_get, cus_mul_long, cus_macc_long, cus_wait
 */
#ifndef CV32A65X_ISA_EXT_H
#define CV32A65X_ISA_EXT_H

#include <stdint.h>

/* ============================================================================
 * 1. Zba: Address-Generation Instructions (OP = 0x33, funct7 = 0x10)
 * ========================================================================== */
static inline uint32_t hw_zba_sh1add(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x2, 0x10, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

static inline uint32_t hw_zba_sh2add(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x4, 0x10, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

static inline uint32_t hw_zba_sh3add(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x6, 0x10, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

/* ============================================================================
 * 2. Zbb: Basic Bit-Manipulation Instructions
 * ========================================================================== */
static inline uint32_t hw_zbb_andn(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x7, 0x20, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

static inline uint32_t hw_zbb_orn(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x6, 0x20, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

static inline uint32_t hw_zbb_xnor(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x4, 0x20, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

static inline uint32_t hw_zbb_clz(uint32_t rs1)
{
    uint32_t rd;
    __asm__ volatile (".insn i 0x13, 0x1, %0, %1, 0x600" : "=r"(rd) : "r"(rs1));
    return rd;
}

static inline uint32_t hw_zbb_ctz(uint32_t rs1)
{
    uint32_t rd;
    __asm__ volatile (".insn i 0x13, 0x1, %0, %1, 0x601" : "=r"(rd) : "r"(rs1));
    return rd;
}

static inline uint32_t hw_zbb_cpop(uint32_t rs1)
{
    uint32_t rd;
    __asm__ volatile (".insn i 0x13, 0x1, %0, %1, 0x602" : "=r"(rd) : "r"(rs1));
    return rd;
}

static inline int32_t hw_zbb_min(int32_t rs1, int32_t rs2)
{
    int32_t rd;
    __asm__ volatile (".insn r 0x33, 0x4, 0x05, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

static inline uint32_t hw_zbb_minu(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x5, 0x05, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

static inline int32_t hw_zbb_max(int32_t rs1, int32_t rs2)
{
    int32_t rd;
    __asm__ volatile (".insn r 0x33, 0x6, 0x05, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

static inline uint32_t hw_zbb_maxu(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x7, 0x05, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

static inline int32_t hw_zbb_sext_b(uint32_t rs1)
{
    int32_t rd;
    __asm__ volatile (".insn i 0x13, 0x1, %0, %1, 0x604" : "=r"(rd) : "r"(rs1));
    return rd;
}

static inline int32_t hw_zbb_sext_h(uint32_t rs1)
{
    int32_t rd;
    __asm__ volatile (".insn i 0x13, 0x1, %0, %1, 0x605" : "=r"(rd) : "r"(rs1));
    return rd;
}

static inline uint32_t hw_zbb_zext_h(uint32_t rs1)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x4, 0x04, %0, %1, x0" : "=r"(rd) : "r"(rs1));
    return rd;
}

static inline uint32_t hw_zbb_rol(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x1, 0x30, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

static inline uint32_t hw_zbb_ror(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x5, 0x30, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

#define HW_ZBB_RORI(rs1_val, shamt5) ({ \
    uint32_t __rd; \
    __asm__ volatile (".insn i 0x13, 0x5, %0, %1, %2" \
                      : "=r"(__rd) \
                      : "r"((uint32_t)(rs1_val)), "i"(0x600 | ((shamt5) & 0x1F))); \
    __rd; \
})

static inline uint32_t hw_zbb_orc_b(uint32_t rs1)
{
    uint32_t rd;
    __asm__ volatile (".insn i 0x13, 0x5, %0, %1, 0x287" : "=r"(rd) : "r"(rs1));
    return rd;
}

static inline uint32_t hw_zbb_rev8(uint32_t rs1)
{
    uint32_t rd;
    __asm__ volatile (".insn i 0x13, 0x5, %0, %1, 0x698" : "=r"(rd) : "r"(rs1));
    return rd;
}

/* ============================================================================
 * 3. Zbc: Carry-Less Multiplication Instructions (OP = 0x33, funct7 = 0x05)
 * ========================================================================== */
static inline uint32_t hw_zbc_clmul(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x1, 0x05, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

static inline uint32_t hw_zbc_clmulr(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x2, 0x05, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

static inline uint32_t hw_zbc_clmulh(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x3, 0x05, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

/* ============================================================================
 * 4. Zbs: Single-Bit Instructions
 * ========================================================================== */
static inline uint32_t hw_zbs_bclr(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x1, 0x24, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

static inline uint32_t hw_zbs_bext(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x5, 0x24, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

static inline uint32_t hw_zbs_binv(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x1, 0x34, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

static inline uint32_t hw_zbs_bset(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x33, 0x1, 0x14, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

#define HW_ZBS_BCLRI(rs1_val, shamt5) ({ \
    uint32_t __rd; \
    __asm__ volatile (".insn i 0x13, 0x1, %0, %1, %2" \
                      : "=r"(__rd) \
                      : "r"((uint32_t)(rs1_val)), "i"(0x480 | ((shamt5) & 0x1F))); \
    __rd; \
})

#define HW_ZBS_BEXTI(rs1_val, shamt5) ({ \
    uint32_t __rd; \
    __asm__ volatile (".insn i 0x13, 0x5, %0, %1, %2" \
                      : "=r"(__rd) \
                      : "r"((uint32_t)(rs1_val)), "i"(0x480 | ((shamt5) & 0x1F))); \
    __rd; \
})

#define HW_ZBS_BINVI(rs1_val, shamt5) ({ \
    uint32_t __rd; \
    __asm__ volatile (".insn i 0x13, 0x1, %0, %1, %2" \
                      : "=r"(__rd) \
                      : "r"((uint32_t)(rs1_val)), "i"(0x680 | ((shamt5) & 0x1F))); \
    __rd; \
})

#define HW_ZBS_BSETI(rs1_val, shamt5) ({ \
    uint32_t __rd; \
    __asm__ volatile (".insn i 0x13, 0x1, %0, %1, %2" \
                      : "=r"(__rd) \
                      : "r"((uint32_t)(rs1_val)), "i"(0x280 | ((shamt5) & 0x1F))); \
    __rd; \
})

/* ============================================================================
 * 5. Zcb: 16-Bit Compressed Instructions (using fixed RVC registers a0/a1)
 *    a0 = x10 (r' = 3'b010), a1 = x11 (r' = 3'b011)
 * ========================================================================== */
static inline uint32_t hw_zcb_c_zext_b(uint32_t v)
{
    register uint32_t a0 __asm__("a0") = v;
    __asm__ volatile (".2byte 0x9D61" : "+r"(a0));
    return a0;
}

static inline int32_t hw_zcb_c_sext_b(uint32_t v)
{
    register uint32_t a0 __asm__("a0") = v;
    __asm__ volatile (".2byte 0x9D65" : "+r"(a0));
    return (int32_t)a0;
}

static inline uint32_t hw_zcb_c_zext_h(uint32_t v)
{
    register uint32_t a0 __asm__("a0") = v;
    __asm__ volatile (".2byte 0x9D69" : "+r"(a0));
    return a0;
}

static inline int32_t hw_zcb_c_sext_h(uint32_t v)
{
    register uint32_t a0 __asm__("a0") = v;
    __asm__ volatile (".2byte 0x9D6D" : "+r"(a0));
    return (int32_t)a0;
}

static inline uint32_t hw_zcb_c_not(uint32_t v)
{
    register uint32_t a0 __asm__("a0") = v;
    __asm__ volatile (".2byte 0x9D75" : "+r"(a0));
    return a0;
}

static inline uint32_t hw_zcb_c_mul(uint32_t x, uint32_t y)
{
    register uint32_t a0 __asm__("a0") = x;
    register uint32_t a1 __asm__("a1") = y;
    __asm__ volatile (".2byte 0x9D4D" : "+r"(a0) : "r"(a1));
    return a0;
}

static inline uint32_t hw_zcb_c_lbu_off3(const volatile void *base)
{
    register uint32_t a0 __asm__("a0") = 0U;
    register const volatile void *a1 __asm__("a1") = base;
    __asm__ volatile (".2byte 0x81E8" : "=r"(a0) : "r"(a1) : "memory");
    return a0;
}

static inline uint32_t hw_zcb_c_lhu_off2(const volatile void *base)
{
    register uint32_t a0 __asm__("a0") = 0U;
    register const volatile void *a1 __asm__("a1") = base;
    __asm__ volatile (".2byte 0x85A8" : "=r"(a0) : "r"(a1) : "memory");
    return a0;
}

static inline int32_t hw_zcb_c_lh_off2(const volatile void *base)
{
    register uint32_t a0 __asm__("a0") = 0U;
    register const volatile void *a1 __asm__("a1") = base;
    __asm__ volatile (".2byte 0x85E8" : "=r"(a0) : "r"(a1) : "memory");
    return (int32_t)a0;
}

static inline void hw_zcb_c_sb_off3(volatile void *base, uint8_t val)
{
    register uint32_t a0 __asm__("a0") = (uint32_t)val;
    register volatile void *a1 __asm__("a1") = base;
    __asm__ volatile (".2byte 0x89E8" :: "r"(a0), "r"(a1) : "memory");
}

static inline void hw_zcb_c_sh_off2(volatile void *base, uint16_t val)
{
    register uint32_t a0 __asm__("a0") = (uint32_t)val;
    register volatile void *a1 __asm__("a1") = base;
    __asm__ volatile (".2byte 0x8DA8" :: "r"(a0), "r"(a1) : "memory");
}

/* ============================================================================
 * 6. CV-X-IF Example Coprocessor Custom-3 (0x7B) Instructions
 * ========================================================================== */
/* Exact encoding of cus_nop (custom-3 0x7B, funct3=0, funct7=0, rd=x0, rs1=x0, rs2=x0) */
#define CVXIF_CUS_NOP_ENCODING  0x0000007BUL

static inline void hw_cvxif_cus_nop(void)
{
    __asm__ volatile (".insn r 0x7B, 0x0, 0x00, x0, x0, x0" ::: "memory");
}

static inline uint32_t hw_cvxif_cus_add(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x7B, 0x1, 0x00, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

static inline uint32_t hw_cvxif_cus_double_rs1(uint32_t rs1)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x7B, 0x1, 0x01, %0, %1, x0" : "=r"(rd) : "r"(rs1));
    return rd;
}

static inline void hw_cvxif_cus_acc_set(uint32_t rs1)
{
    __asm__ volatile (".insn r 0x7B, 0x2, 0x00, x0, %0, x0" :: "r"(rs1) : "memory");
}

static inline uint32_t hw_cvxif_cus_acc_add(uint32_t rs1)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x7B, 0x2, 0x01, %0, %1, x0" : "=r"(rd) : "r"(rs1) : "memory");
    return rd;
}

static inline uint32_t hw_cvxif_cus_acc_get(void)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x7B, 0x2, 0x02, %0, x0, x0" : "=r"(rd) :: "memory");
    return rd;
}

static inline uint32_t hw_cvxif_cus_mul_long(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x7B, 0x2, 0x03, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2));
    return rd;
}

static inline uint32_t hw_cvxif_cus_macc_long(uint32_t rs1, uint32_t rs2)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x7B, 0x2, 0x04, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(rs2) : "memory");
    return rd;
}

static inline uint32_t hw_cvxif_cus_wait(uint32_t rs1, uint32_t cycles_m1)
{
    uint32_t rd;
    __asm__ volatile (".insn r 0x7B, 0x2, 0x05, %0, %1, %2" : "=r"(rd) : "r"(rs1), "r"(cycles_m1));
    return rd;
}

#endif /* CV32A65X_ISA_EXT_H */
