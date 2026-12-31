/* Assertion macro for CV32A65X HAL. */
#ifndef CV32A65X_ASSERT_H
#define CV32A65X_ASSERT_H

#ifdef __cplusplus
extern "C" {
#endif

#if defined(NDEBUG)
#define ASSERT(CHECK)
#else
#define ASSERT(CHECK) \
    do { \
        if (!(CHECK)) { \
            __asm__ volatile ("ebreak"); \
            while (1) {} \
        } \
    } while (0);
#endif

#ifdef __cplusplus
}
#endif

#endif /* CV32A65X_ASSERT_H */
