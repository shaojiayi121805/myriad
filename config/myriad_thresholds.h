/* ============================================================================
  * myriad_thresholds.h - centralized algorithm switching thresholds for Myriad
 *
  * Design constraints:
  *   1. Defaults below are the compile-time defaults of myriad.h (historical
  *      values, some measured on i5-12600KF); without env overrides behavior is unchanged.
  *   2. Each threshold is guarded by #ifndef and can be overridden at compile time
  *      with -D<MACRO>=<value>.
  *   3. scripts/build_single_header.py inlines this file into myriad.h;
  *      src/05_tuning.h reads environment overrides once on first use (same name
  *      as the macro, e.g. MYRIAD_NTT_THRESH=4096); call sites query
  *      myriad::tuning::xxx() instead of hard-coding per-machine constants.
  *   4. No startup benchmark; automatic parts: CPUID/XGETBV ISA selection, single-thread
  *      parallel-threshold disable, hardware-concurrency thread-pool cap; line-to-macro
  *      map is in config/thresholds_mapping.md (line numbers drifted; use symbols).
 *
  * Units:
  *   limb = internal 64-bit limb; chunks = decimal chunk count; ratio = numerator/denominator ratio.
 *
  * Source tags:
  *   measured     - source comments say measured on a machine (mostly i5-12600KF) or microbench;
  *   conservative - comments say to be verified / conservative estimate;
  *   unknown      - source not stated; kept as a conservative default.
 *
  * Note: this file holds only algorithm routing / dispatch thresholds. Capacity limits,
  * correctness bounds and cost-model coefficients are outside; see config/thresholds_inventory.md.
 * ========================================================================== */
#ifndef MYRIAD_THRESHOLDS_H
#define MYRIAD_THRESHOLDS_H

/* --------------------------------------------------------------------------
  * 1. Multiplication / squaring path thresholds (unit: limb)
 * ------------------------------------------------------------------------ */

/* Legacy GJ namespace NTT routing minimum. Source: unknown. */
#ifndef GJ_NTT_THRESHOLD
#define GJ_NTT_THRESHOLD 224
#endif

/* Schoolbook multiplication Karatsuba recursion minimum. Source: unknown. */
#ifndef MYRIAD_KARA_THRESH
#define MYRIAD_KARA_THRESH 48
#endif

/* Squaring Karatsuba recursion minimum. Source: unknown. */
#ifndef MYRIAD_SQR_KARA_THRESH
#define MYRIAD_SQR_KARA_THRESH 56
#endif

/* Toom-3 switch threshold. Source: unknown. */
#ifndef MYRIAD_TOOM_THRESH
#define MYRIAD_TOOM_THRESH 384
#endif

/* Toom-3 balanced-multiply upper bound (toom3EqWins). Source: unknown. */
#ifndef MYRIAD_TOOM_MUL_THRESH
#define MYRIAD_TOOM_MUL_THRESH 560
#endif

/* Toom-4 enable threshold. Default is huge = disabled: 7-way split is slower
  * than Toom-3 on target machines; override manually to enable. Source: measured. */
#ifndef MYRIAD_TOOM4_THRESH
#define MYRIAD_TOOM4_THRESH 1000000000
#endif

/* Karatsuba parallel split minimum. Source: unknown. */
#ifndef MYRIAD_KPAR_MIN
#define MYRIAD_KPAR_MIN 112
#endif

/* Karatsuba parallel split maximum. Source: unknown. */
#ifndef MYRIAD_KPAR_MAX
#define MYRIAD_KPAR_MAX 220
#endif

/* NTT routing minimum; above this size the cost model decides.
  * Source: measured (2026-12-24 microbench: below 1024 NTT loses to Toom/Kara). */
#ifndef MYRIAD_NTT_THRESH
#define MYRIAD_NTT_THRESH 2048
#endif

/* AVX2 double-FFT routing minimum.
  * Source: measured (i5-12600KF pinned, MYRIAD_DISABLE_PAR=1;
  * FFT wins from ~1000 limbs at 8192 points). */
#ifndef MYRIAD_FFT_THRESH
#define MYRIAD_FFT_THRESH 960
#endif

/* Max N for FFT plan (17-bit digit exactness bound; fall back to NTT/Toom).
  * Correctness bound, not a performance threshold. Source: measured (worst coeff <2^51, GMP verified). */
#ifndef MYRIAD_FFT_MAX_N
#define MYRIAD_FFT_MAX_N 262144
#endif

/* MPN internal modular-multiply Karatsuba threshold (internal name KARA_TH). Source: unknown. */
#ifndef GJ_MPN_KARA_TH
#define GJ_MPN_KARA_TH 24
#endif

/* --------------------------------------------------------------------------
  * 2. Division thresholds
 * ------------------------------------------------------------------------ */

/* Burnikel-Ziegler division threshold (unit: limb). Source: unknown. */
#ifndef GJ_BZ_THRESHOLD
#define GJ_BZ_THRESHOLD 2000
#endif

/* BZ base (parameter, not a switch threshold). Source: unknown. */
#ifndef GJ_BZ_BASE
#define GJ_BZ_BASE 32
#endif

/* gjdiv divide-and-conquer BZ base (parameter, not a switch threshold). Source: unknown. */
#ifndef MYRIAD_BZ_BASE
#define MYRIAD_BZ_BASE 131
#endif

/* Newton-iteration division minimum size (unit: limb). Source: unknown. */
#ifndef GJ_DIVNEWTON_MIN
#define GJ_DIVNEWTON_MIN 2000
#endif

/* Divide-and-conquer division minimum size (unit: limb). Source: unknown. */
#ifndef MYRIAD_DIV_DC_MIN
#define MYRIAD_DIV_DC_MIN 48
#endif

/* --------------------------------------------------------------------------
  * 3. GCD / extended GCD thresholds
 * ------------------------------------------------------------------------ */

/* Half-GCD recursion stop size (unit: limb). Source: unknown. */
#ifndef MYRIAD_EGCD_HALF_STOP
#define MYRIAD_EGCD_HALF_STOP 192
#endif

/* Half-GCD acceleration enable minimum (unit: limb). Source: unknown. */
#ifndef MYRIAD_EGCD_HALF_MIN
#define MYRIAD_EGCD_HALF_MIN 2300
#endif

/* Half-GCD reduction target numerator (/DEN). Source: unknown. */
#ifndef MYRIAD_EGCD_HALF_NUM
#define MYRIAD_EGCD_HALF_NUM 52
#endif

/* Half-GCD reduction target denominator. Source: unknown. */
#ifndef MYRIAD_EGCD_HALF_DEN
#define MYRIAD_EGCD_HALF_DEN 100
#endif

/* hgcd base / stop size (unit: limb). Source: unknown. */
#ifndef MYRIAD_HGCD_BASE
#define MYRIAD_HGCD_BASE 192
#endif

/* Single-step hgcd enable minimum (unit: limb).
  * Source: measured (40k-size tuning; after reduction to ~0.75n, fixed Lehmer tail). */
#ifndef MYRIAD_HGCD_ONE_STEP_MIN
#define MYRIAD_HGCD_ONE_STEP_MIN 1950
#endif

/* Fixed Lehmer tail switch point (unit: limb).
  * Note: myriad.h lines 25090/25112/25126/25130 still have inline literal 2190;
  * replace them with this macro when integrating. Source: measured. */
#ifndef MYRIAD_HGCD_FIXED_SWITCH
#define MYRIAD_HGCD_FIXED_SWITCH 2190
#endif

/* Single-step reduction target numerator (/DEN, ~0.75n). Source: measured. */
#ifndef MYRIAD_HGCD_ONE_NUM
#define MYRIAD_HGCD_ONE_NUM 3
#endif

/* Single-step reduction target denominator. Source: measured. */
#ifndef MYRIAD_HGCD_ONE_DEN
#define MYRIAD_HGCD_ONE_DEN 4
#endif

/* hgcd main-loop reduction target numerator (/DEN). Source: measured. */
#ifndef MYRIAD_HGCD_TARGET_NUM
#define MYRIAD_HGCD_TARGET_NUM 54
#endif

/* hgcd main-loop reduction target denominator. Source: measured. */
#ifndef MYRIAD_HGCD_TARGET_DEN
#define MYRIAD_HGCD_TARGET_DEN 100
#endif

/* GCD fixed-tail dispatch upper bound (unit: limb). Source: measured. */
#ifndef MYRIAD_GCD_FIXED_MAX
#define MYRIAD_GCD_FIXED_MAX 4380
#endif

/* --------------------------------------------------------------------------
  * 4. Parallel thresholds
 * ------------------------------------------------------------------------ */

/* General parallel minimum (unit: limb). Source: unknown. */
#ifndef MYRIAD_PAR_MIN
#define MYRIAD_PAR_MIN 200
#endif

/* General parallel maximum (unit: limb). Source: unknown. */
#ifndef MYRIAD_PAR_MAX
#define MYRIAD_PAR_MAX 1500
#endif

/* String parsing parallel minimum (k: 2^k chunks of 19 digits). Source: unknown. */
#ifndef MYRIAD_PARSE_PAR_MIN_K
#define MYRIAD_PARSE_PAR_MIN_K 10
#endif

/* Decimal formatting parallel minimum (unit: chunks). Source: unknown. */
#ifndef MYRIAD_DEC_PAR_MIN
#define MYRIAD_DEC_PAR_MIN 160
#endif

/* --------------------------------------------------------------------------
  * 5. Parse / format leaf thresholds
 * ------------------------------------------------------------------------ */

/* Parse recursion leaf threshold (k: 2^k chunks). Source: unknown. */
#ifndef MYRIAD_PARSE_LEAF
#define MYRIAD_PARSE_LEAF 6
#endif

/* Format recursion leaf threshold (unit: chunks). Source: unknown. */
#ifndef MYRIAD_DEC_LEAF
#define MYRIAD_DEC_LEAF 20
#endif

/* Format recursion minimum (chunks <= 3; currently an inline literal in myriad.h).
  * Source: unknown. */
#ifndef DEC_REC_MIN_CHUNKS
#define DEC_REC_MIN_CHUNKS 3
#endif

/* --------------------------------------------------------------------------
  * 6. SIMD backend dispatch thresholds (unit: limb)
 * ------------------------------------------------------------------------ */

/* SSE2 add/sub minimum. Source: measured (SSE2 add/sub slower than Win64 asm scalar). */
#ifndef MYRIAD_SSE2_MIN
#define MYRIAD_SSE2_MIN 64
#endif

/* AVX2 add/sub minimum. Source: measured (n<=512 similar to scalar; n>=1024 wins). */
#ifndef MYRIAD_AVX2_MIN
#define MYRIAD_AVX2_MIN 1024
#endif

/* AVX512 add/sub minimum. Source: conservative (not measured on real AVX512). */
#ifndef MYRIAD_AVX512_MIN
#define MYRIAD_AVX512_MIN 256
#endif

/* ARM64 NEON add/sub minimum. Source: conservative (not measured on hardware). */
#ifndef MYRIAD_NEON_MIN
#define MYRIAD_NEON_MIN 64
#endif

/* SSE2 xor minimum. Source: unknown. */
#ifndef MYRIAD_XOR_SSE2_MIN
#define MYRIAD_XOR_SSE2_MIN 32
#endif

/* AVX1 xor minimum. Source: unknown. */
#ifndef MYRIAD_XOR_AVX1_MIN
#define MYRIAD_XOR_AVX1_MIN 32
#endif

/* AVX2 xor minimum. Source: unknown. */
#ifndef MYRIAD_XOR_AVX2_MIN
#define MYRIAD_XOR_AVX2_MIN 64
#endif

/* AVX512 xor minimum. Source: conservative. */
#ifndef MYRIAD_XOR_AVX512_MIN
#define MYRIAD_XOR_AVX512_MIN 64
#endif

/* ARM64 NEON xor minimum. Source: conservative. */
#ifndef MYRIAD_XOR_NEON_MIN
#define MYRIAD_XOR_NEON_MIN 32
#endif

/* SSE2 shift minimum. Source: unknown. */
#ifndef MYRIAD_SHIFT_SSE2_MIN
#define MYRIAD_SHIFT_SSE2_MIN 64
#endif

/* AVX2 shift minimum. Source: unknown. */
#ifndef MYRIAD_SHIFT_AVX2_MIN
#define MYRIAD_SHIFT_AVX2_MIN 1024
#endif

/* AVX512 shift minimum. Source: conservative. */
#ifndef MYRIAD_SHIFT_AVX512_MIN
#define MYRIAD_SHIFT_AVX512_MIN 256
#endif

/* ARM64 NEON shift minimum. Source: conservative. */
#ifndef MYRIAD_SHIFT_NEON_MIN
#define MYRIAD_SHIFT_NEON_MIN 64
#endif

/* --------------------------------------------------------------------------
  * 7. GPU / CUDA thresholds
 * ------------------------------------------------------------------------ */

/* Legacy GJ namespace GPU multiply minimum (unit: limb). Source: unknown. */
#ifndef GJ_CUDA_MIN_LIMBS
#define GJ_CUDA_MIN_LIMBS 4096
#endif

/* Legacy GJ namespace batch-interface chunk cap (unit: count). Source: unknown. */
#ifndef GJ_CUDA_BATCH_MAX
#define GJ_CUDA_BATCH_MAX 32
#endif

/* GPU multiply minimum (unit: NTT transform length n, power-of-two u32 words;
 * 16384 is the bucket covering equal operands from ~39k to ~79k decimal digits,
 * so 20k (n=8192) falls back to CPU while 50k (n=16384) uses GPU. Measured 2026-12-30. */
#ifndef MYRIAD_CUDA_MIN_LIMBS
#define MYRIAD_CUDA_MIN_LIMBS 16384
#endif

/* Batch-interface chunk cap (unit: count). Source: unknown. */
#ifndef MYRIAD_CUDA_BATCH_MAX
#define MYRIAD_CUDA_BATCH_MAX 32
#endif

/* --------------------------------------------------------------------------
  * 8. BigFloat decimal chunk fast-path thresholds
 * ------------------------------------------------------------------------ */

/* Fast-path prec cap (decimal significant digits); master switch for all BigFloat decimal paths. Source: unknown. */
#ifndef MYRIAD_BFDEC_PREC_MAX
#define MYRIAD_BFDEC_PREC_MAX 200
#endif

/* Fast-path addition prec cap (decimal significant digits). Source: measured crossover 2026-12-30. */
#ifndef MYRIAD_BFDEC_ADD_PREC_MAX
#define MYRIAD_BFDEC_ADD_PREC_MAX 120
#endif

/* Fast-path subtraction prec cap (decimal significant digits). Source: measured crossover 2026-12-30. */
#ifndef MYRIAD_BFDEC_SUB_PREC_MAX
#define MYRIAD_BFDEC_SUB_PREC_MAX 180
#endif

/* Fast-path multiplication prec cap (decimal significant digits). Source: measured crossover 2026-12-30. */
#ifndef MYRIAD_BFDEC_MUL_PREC_MAX
#define MYRIAD_BFDEC_MUL_PREC_MAX 200
#endif

/* Fast-path division prec cap (decimal significant digits). Source: measured crossover 2026-12-30. */
#ifndef MYRIAD_BFDEC_DIV_PREC_MAX
#define MYRIAD_BFDEC_DIV_PREC_MAX 40
#endif

/* Fast-path exponent-difference upper bound (decimal exponent). Source: unknown. */
#ifndef MYRIAD_BFDEC_EXP_DIFF_MAX
#define MYRIAD_BFDEC_EXP_DIFF_MAX 420
#endif

/* Fixed-capacity 10^8 chunk count (capacity bound, not a performance threshold). Source: unknown. */
#ifndef MYRIAD_BFDEC_DC_MAX
#define MYRIAD_BFDEC_DC_MAX 56
#endif

/* --------------------------------------------------------------------------
  * 9. CPU-feature profile default tiers
 *
  * Mechanism: src/05_tuning.h selects a tier at runtime via CPUID/arch (MYRIAD_PROFILE can force);
  * same-name env vars override tier values; compile-time -D macros still apply. Tiers hold only
  * measured override values; uncovered items fall back to legacy defaults in sections 1-8 (i5-12600KF
  * AVX2 experience/measurements).
 *
  * Tier values (as of 2026-12-27):
  *   legacy  - x86 AVX2 / untuned environment; uses legacy defaults.
  *   avx512  - selected on x86 when AVX-512 is detected; not yet calibrated on real AVX-512;
  *             overrides below reuse legacy values and are marked unmeasured, pending real data.
  *   generic - aarch64 / riscv / other arches; no x86 SIMD kernels, uses legacy values.
 *
  * Priority: same-name env var > compile-time -D macro > tier override > legacy default.
 * ------------------------------------------------------------------------ */

/* avx512 tier: add/sub minimum. Unmeasured; reuses legacy MYRIAD_AVX512_MIN. */
#ifndef MYRIAD_PROFILE_AVX512_MIN
#define MYRIAD_PROFILE_AVX512_MIN MYRIAD_AVX512_MIN
#endif

/* avx512 tier: xor minimum. Unmeasured; reuses legacy MYRIAD_XOR_AVX512_MIN. */
#ifndef MYRIAD_PROFILE_XOR_AVX512_MIN
#define MYRIAD_PROFILE_XOR_AVX512_MIN MYRIAD_XOR_AVX512_MIN
#endif

/* avx512 tier: shift minimum. Unmeasured; reuses legacy MYRIAD_SHIFT_AVX512_MIN. */
#ifndef MYRIAD_PROFILE_SHIFT_AVX512_MIN
#define MYRIAD_PROFILE_SHIFT_AVX512_MIN MYRIAD_SHIFT_AVX512_MIN
#endif

#endif /* MYRIAD_THRESHOLDS_H */
