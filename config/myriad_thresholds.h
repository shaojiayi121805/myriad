/* ============================================================================
 * myriad_thresholds.h — Myriad 算法切换阈值集中配置
 *
 * 设计约束：
 *   1. 本头中的默认值是当前 myriad.h 的编译期默认阈值（历史经验值，部分来自
 *      i5-12600KF 本机实测）；不改环境变量时运行行为与接入前一致。
 *   2. 每个阈值都用 #ifndef 保护：可用编译器命令行 -D<MACRO>=<value> 在编译期
 *      覆盖默认值。
 *   3. 构建单头时 scripts/build_single_header.py 会把本头内联进 myriad.h；
 *      src/05_tuning.h 在首次使用时读取一次环境变量（变量名与宏同名，如
 *      MYRIAD_NTT_THRESH=4096）覆盖默认值，调用点通过 myriad::tuning::xxx()
 *      读取缓存后的配置，不再直接写死单个机器的数值。
 *   4. 阈值不自动做启动基准测试；自动部分仅包括 CPUID/XGETBV 指令集选择、
 *      单线程时关闭并行阈值、线程池上限跟随硬件并发（可用 MYRIAD_MAX_THREADS 覆盖）。
 *      行号 -> 宏 的原始映射见 config/thresholds_mapping.md（行号已漂移，以符号为准）。
 *
 * 单位：
 *   limb  = 内部 64 位 limb；chunks = 十进制分块数；ratio = 分子/分母比例。
 *
 * 来源标注：
 *   measured    —— 源码注释明示在某机器（多为 i5-12600KF）或 microbench 实测；
 *   conservative—— 注释标注待验 / 保守估计；
 *   unknown     —— 注释未注明来源，按保守默认保留。
 *
 * 注意：本头只放“算法路径切换 / 分派门限”。容量上限、正确性边界、代价模型
 * 系数不在本头内，清单见 config/thresholds_inventory.md。
 * ========================================================================== */
#ifndef MYRIAD_THRESHOLDS_H
#define MYRIAD_THRESHOLDS_H

/* --------------------------------------------------------------------------
 * 一、乘法 / 平方路径切换阈值（单位：limb）
 * ------------------------------------------------------------------------ */

/* 旧 GJ 命名空间 NTT 路由下限。来源：unknown。 */
#ifndef GJ_NTT_THRESHOLD
#define GJ_NTT_THRESHOLD 224
#endif

/* 普通乘法 Karatsuba 递归下限。来源：unknown。 */
#ifndef MYRIAD_KARA_THRESH
#define MYRIAD_KARA_THRESH 48
#endif

/* 平方 Karatsuba 递归下限。来源：unknown。 */
#ifndef MYRIAD_SQR_KARA_THRESH
#define MYRIAD_SQR_KARA_THRESH 56
#endif

/* Toom-3 切换阈值。来源：unknown。 */
#ifndef MYRIAD_TOOM_THRESH
#define MYRIAD_TOOM_THRESH 384
#endif

/* Toom-3 均衡乘上界（toom3EqWins）。来源：unknown。 */
#ifndef MYRIAD_TOOM_MUL_THRESH
#define MYRIAD_TOOM_MUL_THRESH 560
#endif

/* Toom-4 启用阈值。默认极大值即禁用：7 路拆分在目标机慢于 Toom-3，
 * 需手动覆盖才开启。来源：measured。 */
#ifndef MYRIAD_TOOM4_THRESH
#define MYRIAD_TOOM4_THRESH 1000000000
#endif

/* Karatsuba 并行拆分下限。来源：unknown。 */
#ifndef MYRIAD_KPAR_MIN
#define MYRIAD_KPAR_MIN 112
#endif

/* Karatsuba 并行拆分上限。来源：unknown。 */
#ifndef MYRIAD_KPAR_MAX
#define MYRIAD_KPAR_MAX 220
#endif

/* NTT 路由下限；达到该规模后由代价模型决定是否走 NTT。
 * 来源：measured（2026-12-24 microbench：1024 以下 NTT 劣于 Toom/Kara）。 */
#ifndef MYRIAD_NTT_THRESH
#define MYRIAD_NTT_THRESH 2048
#endif

/* AVX2 double-FFT 路由下限。
 * 来源：measured（i5-12600KF 绑核、MYRIAD_DISABLE_PAR=1，
 * 8192 点带 ~1000 limb 起 FFT 胜出）。 */
#ifndef MYRIAD_FFT_THRESH
#define MYRIAD_FFT_THRESH 960
#endif

/* FFT 计划最大 N（17-bit 数字精确性上界，超出回退 NTT/Toom）。
 * 属正确性边界，非性能阈值。来源：measured（最坏系数 <2^51，已对 GMP 验证）。 */
#ifndef MYRIAD_FFT_MAX_N
#define MYRIAD_FFT_MAX_N 262144
#endif

/* MPN 内部模乘 Karatsuba 阈值（源码内名 KARA_TH）。来源：unknown。 */
#ifndef GJ_MPN_KARA_TH
#define GJ_MPN_KARA_TH 24
#endif

/* --------------------------------------------------------------------------
 * 二、除法阈值
 * ------------------------------------------------------------------------ */

/* Burnikel-Ziegler 除法门限（单位：limb）。来源：unknown。 */
#ifndef GJ_BZ_THRESHOLD
#define GJ_BZ_THRESHOLD 2000
#endif

/* BZ 基（参数，非切换阈值）。来源：unknown。 */
#ifndef GJ_BZ_BASE
#define GJ_BZ_BASE 32
#endif

/* gjdiv 分治除法 BZ 基（参数，非切换阈值）。来源：unknown。 */
#ifndef MYRIAD_BZ_BASE
#define MYRIAD_BZ_BASE 131
#endif

/* Newton 迭代除法最小规模（单位：limb）。来源：unknown。 */
#ifndef GJ_DIVNEWTON_MIN
#define GJ_DIVNEWTON_MIN 2000
#endif

/* 分治除法最小规模（单位：limb）。来源：unknown。 */
#ifndef MYRIAD_DIV_DC_MIN
#define MYRIAD_DIV_DC_MIN 48
#endif

/* --------------------------------------------------------------------------
 * 三、GCD / 扩展 GCD 阈值
 * ------------------------------------------------------------------------ */

/* 半 GCD 递归停止规模（单位：limb）。来源：unknown。 */
#ifndef MYRIAD_EGCD_HALF_STOP
#define MYRIAD_EGCD_HALF_STOP 192
#endif

/* 半 GCD 加速启用下限（单位：limb）。来源：unknown。 */
#ifndef MYRIAD_EGCD_HALF_MIN
#define MYRIAD_EGCD_HALF_MIN 2300
#endif

/* 半 GCD 缩减目标分子（/DEN）。来源：unknown。 */
#ifndef MYRIAD_EGCD_HALF_NUM
#define MYRIAD_EGCD_HALF_NUM 52
#endif

/* 半 GCD 缩减目标分母。来源：unknown。 */
#ifndef MYRIAD_EGCD_HALF_DEN
#define MYRIAD_EGCD_HALF_DEN 100
#endif

/* hgcd 基数 / 停止规模（单位：limb）。来源：unknown。 */
#ifndef MYRIAD_HGCD_BASE
#define MYRIAD_HGCD_BASE 192
#endif

/* 单步 hgcd 启用下限（单位：limb）。
 * 来源：measured（40k 规模调优，缩减到 ~0.75n 后接固定 Lehmer 尾）。 */
#ifndef MYRIAD_HGCD_ONE_STEP_MIN
#define MYRIAD_HGCD_ONE_STEP_MIN 1950
#endif

/* 固定 Lehmer 尾切换点（单位：limb）。
 * 注意：myriad.h 25090/25112/25126/25130 等处仍有 2190 内联字面量，
 * 接入时一并替换为本宏。来源：measured。 */
#ifndef MYRIAD_HGCD_FIXED_SWITCH
#define MYRIAD_HGCD_FIXED_SWITCH 2190
#endif

/* 单步缩减目标分子（/DEN，~0.75n）。来源：measured。 */
#ifndef MYRIAD_HGCD_ONE_NUM
#define MYRIAD_HGCD_ONE_NUM 3
#endif

/* 单步缩减目标分母。来源：measured。 */
#ifndef MYRIAD_HGCD_ONE_DEN
#define MYRIAD_HGCD_ONE_DEN 4
#endif

/* hgcd 主循环缩减目标分子（/DEN）。来源：measured。 */
#ifndef MYRIAD_HGCD_TARGET_NUM
#define MYRIAD_HGCD_TARGET_NUM 54
#endif

/* hgcd 主循环缩减目标分母。来源：measured。 */
#ifndef MYRIAD_HGCD_TARGET_DEN
#define MYRIAD_HGCD_TARGET_DEN 100
#endif

/* GCD 固定尾部分派上界（单位：limb）。来源：measured。 */
#ifndef MYRIAD_GCD_FIXED_MAX
#define MYRIAD_GCD_FIXED_MAX 4380
#endif

/* --------------------------------------------------------------------------
 * 四、并行阈值
 * ------------------------------------------------------------------------ */

/* 通用并行下限（单位：limb）。来源：unknown。 */
#ifndef MYRIAD_PAR_MIN
#define MYRIAD_PAR_MIN 200
#endif

/* 通用并行上限（单位：limb）。来源：unknown。 */
#ifndef MYRIAD_PAR_MAX
#define MYRIAD_PAR_MAX 1500
#endif

/* 字符串解析并行下限（k：2^k 个 19 位块）。来源：unknown。 */
#ifndef MYRIAD_PARSE_PAR_MIN_K
#define MYRIAD_PARSE_PAR_MIN_K 10
#endif

/* 十进制格式化并行下限（单位：chunks）。来源：unknown。 */
#ifndef MYRIAD_DEC_PAR_MIN
#define MYRIAD_DEC_PAR_MIN 160
#endif

/* --------------------------------------------------------------------------
 * 五、解析 / 格式化叶阈值
 * ------------------------------------------------------------------------ */

/* 解析递归叶阈值（k：2^k 块）。来源：unknown。 */
#ifndef MYRIAD_PARSE_LEAF
#define MYRIAD_PARSE_LEAF 6
#endif

/* 格式化递归叶阈值（单位：chunks）。来源：unknown。 */
#ifndef MYRIAD_DEC_LEAF
#define MYRIAD_DEC_LEAF 20
#endif

/* 格式化递归下限（chunks <= 3，当前 myriad.h 为内联字面量）。
 * 来源：unknown。 */
#ifndef DEC_REC_MIN_CHUNKS
#define DEC_REC_MIN_CHUNKS 3
#endif

/* --------------------------------------------------------------------------
 * 六、SIMD 后端分派阈值（单位：limb）
 * ------------------------------------------------------------------------ */

/* SSE2 加/减下限。来源：measured（SSE2 加/减慢于 Win64 asm 标量）。 */
#ifndef MYRIAD_SSE2_MIN
#define MYRIAD_SSE2_MIN 64
#endif

/* AVX2 加/减下限。来源：measured（n<=512 与标量往返，n>=1024 起稳定胜出）。 */
#ifndef MYRIAD_AVX2_MIN
#define MYRIAD_AVX2_MIN 1024
#endif

/* AVX512 加/减下限。来源：conservative（未在真实 AVX512 机实测，待验）。 */
#ifndef MYRIAD_AVX512_MIN
#define MYRIAD_AVX512_MIN 256
#endif

/* ARM64 NEON 加/减下限。来源：conservative（未在真机标定，待验）。 */
#ifndef MYRIAD_NEON_MIN
#define MYRIAD_NEON_MIN 64
#endif

/* SSE2 xor 下限。来源：unknown。 */
#ifndef MYRIAD_XOR_SSE2_MIN
#define MYRIAD_XOR_SSE2_MIN 32
#endif

/* AVX1 xor 下限。来源：unknown。 */
#ifndef MYRIAD_XOR_AVX1_MIN
#define MYRIAD_XOR_AVX1_MIN 32
#endif

/* AVX2 xor 下限。来源：unknown。 */
#ifndef MYRIAD_XOR_AVX2_MIN
#define MYRIAD_XOR_AVX2_MIN 64
#endif

/* AVX512 xor 下限。来源：conservative。 */
#ifndef MYRIAD_XOR_AVX512_MIN
#define MYRIAD_XOR_AVX512_MIN 64
#endif

/* ARM64 NEON xor 下限。来源：conservative。 */
#ifndef MYRIAD_XOR_NEON_MIN
#define MYRIAD_XOR_NEON_MIN 32
#endif

/* SSE2 移位下限。来源：unknown。 */
#ifndef MYRIAD_SHIFT_SSE2_MIN
#define MYRIAD_SHIFT_SSE2_MIN 64
#endif

/* AVX2 移位下限。来源：unknown。 */
#ifndef MYRIAD_SHIFT_AVX2_MIN
#define MYRIAD_SHIFT_AVX2_MIN 1024
#endif

/* AVX512 移位下限。来源：conservative。 */
#ifndef MYRIAD_SHIFT_AVX512_MIN
#define MYRIAD_SHIFT_AVX512_MIN 256
#endif

/* ARM64 NEON 移位下限。来源：conservative。 */
#ifndef MYRIAD_SHIFT_NEON_MIN
#define MYRIAD_SHIFT_NEON_MIN 64
#endif

/* --------------------------------------------------------------------------
 * 七、GPU / CUDA 阈值
 * ------------------------------------------------------------------------ */

/* 旧 GJ 命名空间 GPU 乘法下限（单位：limb）。来源：unknown。 */
#ifndef GJ_CUDA_MIN_LIMBS
#define GJ_CUDA_MIN_LIMBS 4096
#endif

/* 旧 GJ 命名空间批量接口分批上限（单位：count）。来源：unknown。 */
#ifndef GJ_CUDA_BATCH_MAX
#define GJ_CUDA_BATCH_MAX 32
#endif

/* GPU 乘法下限（单位：limb）。来源：unknown。 */
#ifndef MYRIAD_CUDA_MIN_LIMBS
#define MYRIAD_CUDA_MIN_LIMBS 16384
#endif

/* 批量接口分批上限（单位：count）。来源：unknown。 */
#ifndef MYRIAD_CUDA_BATCH_MAX
#define MYRIAD_CUDA_BATCH_MAX 32
#endif

/* --------------------------------------------------------------------------
 * 八、BigFloat 十进制分块快路径门限
 * ------------------------------------------------------------------------ */

/* 快路径 prec 上限（十进制有效位）。来源：unknown。 */
#ifndef MYRIAD_BFDEC_PREC_MAX
#define MYRIAD_BFDEC_PREC_MAX 200
#endif

/* 快路径除法 prec 上限（十进制有效位）。来源：unknown。 */
#ifndef MYRIAD_BFDEC_DIV_PREC_MAX
#define MYRIAD_BFDEC_DIV_PREC_MAX 120
#endif

/* 快路径允许的指数差上界（十进制指数）。来源：unknown。 */
#ifndef MYRIAD_BFDEC_EXP_DIFF_MAX
#define MYRIAD_BFDEC_EXP_DIFF_MAX 420
#endif

/* 固定容量 10^8 块数（容量边界，非性能阈值）。来源：unknown。 */
#ifndef MYRIAD_BFDEC_DC_MAX
#define MYRIAD_BFDEC_DC_MAX 56
#endif

/* --------------------------------------------------------------------------
 * 九、按 CPU 特征分档默认值（profile tiers）
 *
 * 机制：src/05_tuning.h 运行期先按 CPUID/架构选档（MYRIAD_PROFILE 可强制），
 * 同名环境变量覆盖档位值，编译期 -D 显式宏仍生效。档位只承载“有实测依据”的
 * 覆盖值；未覆盖项回落到第一节~第八节的 legacy 默认值（i5-12600KF AVX2 经验/
 * 实测）。
 *
 * 档位取值（截至 2026-12-27）：
 *   legacy  —— x86 AVX2 / 未细分环境；沿用 legacy 默认值。
 *   avx512  —— x86 且探测到 AVX-512 时选用；**尚未在真实 AVX-512 机型标定**，
 *              下列覆盖值暂沿用 legacy，标注“未实测”，待真实 AVX-512 数据回填。
 *   generic —— aarch64 / riscv / 其他架构；无 x86 专用 SIMD 内核，沿用 legacy。
 *
 * 优先级：同名环境变量 > 编译期 -D 宏 > 档位覆盖值 > legacy 默认值。
 * ------------------------------------------------------------------------ */

/* avx512 档：加/减下限。未实测，沿用 legacy MYRIAD_AVX512_MIN。 */
#ifndef MYRIAD_PROFILE_AVX512_MIN
#define MYRIAD_PROFILE_AVX512_MIN MYRIAD_AVX512_MIN
#endif

/* avx512 档：xor 下限。未实测，沿用 legacy MYRIAD_XOR_AVX512_MIN。 */
#ifndef MYRIAD_PROFILE_XOR_AVX512_MIN
#define MYRIAD_PROFILE_XOR_AVX512_MIN MYRIAD_XOR_AVX512_MIN
#endif

/* avx512 档：移位下限。未实测，沿用 legacy MYRIAD_SHIFT_AVX512_MIN。 */
#ifndef MYRIAD_PROFILE_SHIFT_AVX512_MIN
#define MYRIAD_PROFILE_SHIFT_AVX512_MIN MYRIAD_SHIFT_AVX512_MIN
#endif

#endif /* MYRIAD_THRESHOLDS_H */
