// What glibc's mathematical functions want from the rest of glibc, for a program that never asks for errno or the processor's flags.
#ifndef FTL_GLIBC
#define FTL_GLIBC
#include <errno.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#undef __set_errno
#define __set_errno(e) ((void)0)
#define libm_alias_double(a, b)
#define libm_alias_float(a, b)
#define libm_alias_finite(a, b)
#define libm_alias_double_other(a, b)
#define strong_alias(a, b)
#define weak_alias(a, b)
#define attribute_hidden
#undef __glibc_likely
#undef __glibc_unlikely
#define __glibc_likely(x) __builtin_expect(!!(x), 1)
#define __glibc_unlikely(x) __builtin_expect(!!(x), 0)
#define SET_RESTORE_ROUND(x)
#define SET_RESTORE_ROUND_53BIT(x)
#define math_check_force_underflow(x) ((void)0)
#define math_check_force_underflow_nonneg(x) ((void)0)
#define math_force_eval(x) ((void)0)
#define math_opt_barrier(x) (x)
#define math_narrow_eval(x) (x)
#define DIAG_PUSH_NEEDS_COMMENT
#define DIAG_POP_NEEDS_COMMENT
#define DIAG_IGNORE_O_NEEDS_COMMENT(a, b)
#define DIAG_IGNORE_Os_NEEDS_COMMENT(a, b)
#define DIAG_IGNORE_NEEDS_COMMENT(a, b)
#define LIBM_SVID_COMPAT 0
#define FIX_INT_FP_CONVERT_ZERO 0
#define HIGH_ORDER_BIT_IS_SET_FOR_SNAN 0
#define USE_FMAX_BUILTIN 0
#define USE_FMIN_BUILTIN 0
#define LITTLE_ENDI 1
#undef __always_inline
#define __always_inline inline __attribute__((always_inline))
#define HIGH_HALF 1
#define LOW_HALF 0
#define __frexp __builtin_frexp
#define __ldexp __builtin_ldexp
#define __frexpf __builtin_frexpf
#define __ldexpf __builtin_ldexpf
#define __copysign __builtin_copysign
#define __copysignf __builtin_copysignf
typedef union { double value; struct { uint32_t lsw, msw; } parts; uint64_t word; } ftl_double;
typedef union { float value; uint32_t word; } ftl_float;
#define EXTRACT_WORDS(h, l, d) do { ftl_double u_; u_.value = (d); (h) = u_.parts.msw; (l) = u_.parts.lsw; } while (0)
#define EXTRACT_WORDS64(i, d) do { ftl_double u_; u_.value = (d); (i) = u_.word; } while (0)
#define GET_HIGH_WORD(h, d) do { ftl_double u_; u_.value = (d); (h) = u_.parts.msw; } while (0)
#define GET_LOW_WORD(l, d) do { ftl_double u_; u_.value = (d); (l) = u_.parts.lsw; } while (0)
#define INSERT_WORDS(d, h, l) do { ftl_double u_; u_.parts.msw = (h); u_.parts.lsw = (l); (d) = u_.value; } while (0)
#define INSERT_WORDS64(d, i) do { ftl_double u_; u_.word = (i); (d) = u_.value; } while (0)
#define SET_HIGH_WORD(d, v) do { ftl_double u_; u_.value = (d); u_.parts.msw = (v); (d) = u_.value; } while (0)
#define SET_LOW_WORD(d, v) do { ftl_double u_; u_.value = (d); u_.parts.lsw = (v); (d) = u_.value; } while (0)
#define GET_FLOAT_WORD(i, d) do { ftl_float u_; u_.value = (d); (i) = u_.word; } while (0)
#define SET_FLOAT_WORD(d, i) do { ftl_float u_; u_.word = (i); (d) = u_.value; } while (0)
int __branred(double, double*, double*);
float __kernel_tanf(float, float, int);
#endif
