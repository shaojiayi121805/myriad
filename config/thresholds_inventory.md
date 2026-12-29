# Myriad 阈值盘点表（thresholds inventory）

- 源文件：`config/myriad_thresholds.h`（集中默认值）、`myriad.h`（单头，当前 `#define` 行）、`src/05_tuning.h`（运行期环境覆盖）
- 生成日期：2026-12-30
- 基线 HEAD：`59d9289`（worktree `ext-backends`，当前工作树含未提交改动）
- 配套机器可读清单：`config/thresholds_inventory.json`
- 单位约定：`limb` = 内部 64 位 limb；`chunks`/`log2 chunks` 见用途；`decimal-digit` = 十进制有效位；`NTT transform length (u32 words)` 为 GPU 分桶用的 NTT 变换长度（沿用历史宏名 `MYRIAD_CUDA_MIN_LIMBS`，但单位不是 limb）。
- 行号约定：`myriad.h 定义行` 是当前单头中的 `#define` 行；`调用点（src）` 为当前源码首个调用位置（完整列表见 JSON `call_sites`）；标 `无后续调用点` 表示当前源码仅在 `05_tuning.h` 登记/读环境变量。
- 证据来源：`measured` = 源码注释明示实测（多数在 i5-12600KF）；`conservative` = 注释标注待验/保守估计；`unknown` = 注释未注明来源。
- 可测性：`indirect` = 公开接口只能测整体代价曲线；`no` = 依赖线程/GPU/内部实现或当前无调用点，本机无法隔离测量。

## 一、乘法 / 平方路径切换阈值

| 宏名 | 当前默认值 | myriad.h 定义行 | 调用点（src） | 所在函数 / 用途 | 单位 | 可测性 | 证据来源 |
|---|---:|---:|---|---|---|---|---|
| GJ_NTT_THRESHOLD | 224 | 635 | 05_tuning.h:134（无后续调用点） | GJ_ 旧命名空间 NTT 路由 | limb | no | unknown（当前源码仅 05_tuning.h 读取，无实际调用点） |
| MYRIAD_KARA_THRESH | 48 | 640 | 35_mul_fast.h:170 等 14 处 | mulKaraNeed / mulKaraA 分派 | limb | indirect | unknown |
| MYRIAD_SQR_KARA_THRESH | 56 | 645 | 35_mul_fast.h:1246 等 3 处 | sqrKaraA 分派 | limb | indirect | unknown |
| MYRIAD_TOOM_THRESH | 384 | 650 | 35_mul_fast.h:1250 等 2 处 | Toom-3 分派 | limb | indirect | unknown |
| MYRIAD_TOOM_MUL_THRESH | 560 | 655 | 35_mul_fast.h:1141 等 3 处 | toom3EqWins | limb | indirect | unknown |
| MYRIAD_TOOM4_THRESH | 1000000000 | 661 | 35_mul_fast.h:1202 等 4 处 | mulKaraNeed | limb | no | measured（注释: 7 路拆分在目标机慢于 Toom-3，需手动覆盖才开启） |
| MYRIAD_KPAR_MIN | 112 | 666 | 35_mul_fast.h:169 等 4 处 | mulKaraNeed 并行分支 | limb | no | unknown |
| MYRIAD_KPAR_MAX | 220 | 671 | 35_mul_fast.h:169 等 4 处 | mulKaraNeed 并行分支 | limb | no | unknown |
| MYRIAD_NTT_THRESH | 2048 | 677 | 35_mul_fast.h:36 等 10 处 | nttWins 路由 | limb | indirect | measured（注释: 2026-12-24 microbench，1024 以下 NTT 劣于 Toom/Kara） |
| MYRIAD_FFT_THRESH | 960 | 684 | 35_mul_fast.h:3477 | fftWins 路由 | limb | indirect | measured（注释: i5-12600KF 绑核、MYRIAD_DISABLE_PAR=1，8192 点带 ~1000 limb 起 FFT 胜出） |
| MYRIAD_FFT_MAX_N | 262144 | 690 | 35_mul_fast.h:2650 等 5 处 | fftWins / fftMulRaw 正确性边界 | fft-point | no | measured（注释: 最坏情况系数 <2^51，已对 GMP 验证；属正确性边界而非性能阈值） |
| GJ_MPN_KARA_TH | 24 | 695 | 05_tuning.h:135（无后续调用点） | namespace GJ_MPN mul/sqr | limb | no | unknown（当前源码仅 05_tuning.h 读取，无实际调用点） |

## 二、除法阈值

| 宏名 | 当前默认值 | myriad.h 定义行 | 调用点（src） | 所在函数 / 用途 | 单位 | 可测性 | 证据来源 |
|---|---:|---:|---|---|---|---|---|
| GJ_BZ_THRESHOLD | 2000 | 704 | 05_tuning.h:136（无后续调用点） | BZ 除法分派 | limb | indirect | unknown（当前源码仅 05_tuning.h 读取，无实际调用点） |
| GJ_BZ_BASE | 32 | 709 | 05_tuning.h:137（无后续调用点） | BZ 除法 | base | no | unknown（当前源码仅 05_tuning.h 读取，无实际调用点） |
| MYRIAD_BZ_BASE | 131 | 714 | 40_divmod.h:800 等 3 处 | namespace gjdiv | base | no | unknown |
| GJ_DIVNEWTON_MIN | 2000 | 719 | 05_tuning.h:139（无后续调用点） | Newton 除法分派 | limb | indirect | unknown（当前源码仅 05_tuning.h 读取，无实际调用点） |
| MYRIAD_DIV_DC_MIN | 48 | 724 | 40_divmod.h:1576 | gjdiv 入口 | limb | indirect | unknown |

## 三、GCD / 扩展 GCD 阈值

| 宏名 | 当前默认值 | myriad.h 定义行 | 调用点（src） | 所在函数 / 用途 | 单位 | 可测性 | 证据来源 |
|---|---:|---:|---|---|---|---|---|
| MYRIAD_EGCD_HALF_STOP | 192 | 733 | 50_gcd.h:1494 等 3 处 | egcdLehmerT | limb | no | unknown |
| MYRIAD_EGCD_HALF_MIN | 2300 | 738 | 50_gcd.h:1494 | egcd 分派 | limb | no | unknown |
| MYRIAD_EGCD_HALF_NUM | 52 | 743 | 50_gcd.h:1946 | egcdHalf | ratio_num | no | unknown |
| MYRIAD_EGCD_HALF_DEN | 100 | 748 | 50_gcd.h:1946 | egcdHalf | ratio_den | no | unknown |
| MYRIAD_HGCD_BASE | 192 | 753 | 50_gcd.h:2230 等 2 处 | hgcd | limb | no | unknown |
| MYRIAD_HGCD_ONE_STEP_MIN | 1950 | 759 | 50_gcd.h:2383 | gcdHalf | limb | no | measured（注释: 40k 规模调优，缩减到 ~0.75n 后接固定 Lehmer 尾） |
| MYRIAD_HGCD_FIXED_SWITCH | 2190 | 766 | 50_gcd.h:2382 等 4 处 | gcdHalf 分派 | limb | no | measured（源码注释 measured；旧版盘点中的 25090/25112/25126/25130 行号已过时） |
| MYRIAD_HGCD_ONE_NUM | 3 | 771 | 50_gcd.h:2387 | gcdHalf 单步 | ratio_num | no | measured |
| MYRIAD_HGCD_ONE_DEN | 4 | 776 | 50_gcd.h:2387 | gcdHalf 单步 | ratio_den | no | measured |
| MYRIAD_HGCD_TARGET_NUM | 54 | 781 | 50_gcd.h:2422 | gcdHalf 主循环 | ratio_num | no | measured |
| MYRIAD_HGCD_TARGET_DEN | 100 | 786 | 50_gcd.h:2422 | gcdHalf 主循环 | ratio_den | no | measured |
| MYRIAD_GCD_FIXED_MAX | 4380 | 791 | 50_gcd.h:2402 等 2 处 | gcdLehmer | limb | no | measured |

## 四、并行阈值

| 宏名 | 当前默认值 | myriad.h 定义行 | 调用点（src） | 所在函数 / 用途 | 单位 | 可测性 | 证据来源 |
|---|---:|---:|---|---|---|---|---|
| MYRIAD_PAR_MIN | 200 | 800 | 35_mul_fast.h:739 等 11 处 | ParJob 分派 | limb | no | unknown |
| MYRIAD_PAR_MAX | 1500 | 805 | 35_mul_fast.h:739 等 8 处 | ParJob 分派 | limb | no | unknown |
| MYRIAD_PARSE_PAR_MIN_K | 10 | 810 | 45_decimal_io.h:67 | parseRecArr | log2 chunks | no | unknown |
| MYRIAD_DEC_PAR_MIN | 160 | 815 | 45_decimal_io.h:270 | rec（十进制格式化） | chunks | no | unknown |

## 五、解析 / 格式化叶阈值

| 宏名 | 当前默认值 | myriad.h 定义行 | 调用点（src） | 所在函数 / 用途 | 单位 | 可测性 | 证据来源 |
|---|---:|---:|---|---|---|---|---|
| MYRIAD_PARSE_LEAF | 6 | 824 | 45_decimal_io.h:56 | parseRecArr | log2 chunks | indirect | unknown |
| MYRIAD_DEC_LEAF | 20 | 829 | 45_decimal_io.h:246 | rec（十进制格式化） | chunks | indirect | unknown |
| DEC_REC_MIN_CHUNKS | 3 | 835 | 45_decimal_io.h:246 | toDec 递归展开 | chunks | no | unknown（当前源码通过 05_tuning.h 读取，不再使用内联字面量） |

## 六、SIMD 后端分派阈值（u64 limbs）

| 宏名 | 当前默认值 | myriad.h 定义行 | 调用点（src） | 所在函数 / 用途 | 单位 | 可测性 | 证据来源 |
|---|---:|---:|---|---|---|---|---|
| MYRIAD_SSE2_MIN | 64 | 844 | 10_limb_kernel.h:777 等 6 处 | add/sub SIMD 分派 | limb | no | measured（注释: SSE2 加/减慢于 Win64 asm 标量，仅强制 sse2 或通用标量路径启用） |
| MYRIAD_AVX2_MIN | 1024 | 849 | 10_limb_kernel.h:776 等 2 处 | add/sub SIMD 分派 | limb | no | measured（注释: n<=512 与标量往返，n>=1024 起稳定胜出） |
| MYRIAD_AVX512_MIN | 256 | 854 | 10_limb_kernel.h:775 等 2 处 | add/sub SIMD 分派 | limb | no | conservative（注释: 未在真实 AVX512 机实测（待验），保守阈值） |
| MYRIAD_NEON_MIN | 64 | 859 | 10_limb_kernel.h:780 等 4 处 | 10_limb_kernel.h:780/791/870/889（neonMin()） | limb | no | conservative（源码注释：conservative (not measured on hardware)） |
| MYRIAD_XOR_SSE2_MIN | 32 | 864 | 10_limb_kernel.h:800 | xor SIMD 分派 | limb | no | unknown |
| MYRIAD_XOR_AVX1_MIN | 32 | 869 | 10_limb_kernel.h:799 | xor SIMD 分派 | limb | no | unknown |
| MYRIAD_XOR_AVX2_MIN | 64 | 874 | 10_limb_kernel.h:798 | xor SIMD 分派 | limb | no | unknown |
| MYRIAD_XOR_AVX512_MIN | 64 | 879 | 10_limb_kernel.h:797 | xor SIMD 分派 | limb | no | conservative |
| MYRIAD_XOR_NEON_MIN | 32 | 884 | 10_limb_kernel.h:803 | 10_limb_kernel.h:803（xorNeonMin()） | limb | no | conservative（源码注释：conservative (not measured on hardware)） |
| MYRIAD_SHIFT_SSE2_MIN | 64 | 889 | 05_tuning.h:181（无后续调用点） | shl/shr SIMD 分派 | limb | no | unknown（当前源码仅 05_tuning.h 读取，无实际调用点） |
| MYRIAD_SHIFT_AVX2_MIN | 1024 | 894 | 10_limb_kernel.h:810 等 2 处 | shl/shr SIMD 分派 | limb | no | unknown |
| MYRIAD_SHIFT_AVX512_MIN | 256 | 899 | 10_limb_kernel.h:809 等 2 处 | shl/shr SIMD 分派 | limb | no | conservative |
| MYRIAD_SHIFT_NEON_MIN | 64 | 904 | 10_limb_kernel.h:813 等 2 处 | 10_limb_kernel.h:813/823（shiftNeonMin()） | limb | no | conservative（源码注释：conservative (not measured on hardware)） |

## 七、GPU / CUDA 阈值

| 宏名 | 当前默认值 | myriad.h 定义行 | 调用点（src） | 所在函数 / 用途 | 单位 | 可测性 | 证据来源 |
|---|---:|---:|---|---|---|---|---|
| GJ_CUDA_MIN_LIMBS | 4096 | 913 | 05_tuning.h:186（无后续调用点） | GJ_ CUDA 分派 | limb | no | unknown（当前源码仅 05_tuning.h 读取，无实际调用点） |
| GJ_CUDA_BATCH_MAX | 32 | 918 | 05_tuning.h:187（无后续调用点） | GJ_ CUDA 批量 | count | no | unknown（当前源码仅 05_tuning.h 读取，无实际调用点） |
| MYRIAD_CUDA_MIN_LIMBS | 16384 | 925 | 35_mul_fast.h:3760 等 2 处 | 普通乘法/GPU 自适应分流 | NTT transform length (u32 words) | no | measured（源码注释：measured 2026-12-30；沿用历史宏名 MYRIAD_CUDA_MIN_LIMBS，但单位不是 limb） |
| MYRIAD_CUDA_BATCH_MAX | 32 | 930 | 85_gpu_runtime.h:189 | MYRIAD CUDA 批量 | count | no | unknown |

## 八、BigFloat 十进制分块快路径门限

| 宏名 | 当前默认值 | myriad.h 定义行 | 调用点（src） | 所在函数 / 用途 | 单位 | 可测性 | 证据来源 |
|---|---:|---:|---|---|---|---|---|
| MYRIAD_BFDEC_PREC_MAX | 200 | 939 | 95_bigtypes.h:1010 等 5 处 | BigFloat 十进制分块快路径 | decimal-digit | indirect | unknown（源码注释 Source unknown；05_tuning.h:160-168 读取并把各子 cap 夹紧到总上限） |
| MYRIAD_BFDEC_ADD_PREC_MAX | 120 | 944 | 95_bigtypes.h:1080 | 95_bigtypes.h:1080（bfdecAddPrecMax()，flipB=false） | decimal-digit | indirect | measured（源码注释：measured crossover 2026-12-30） |
| MYRIAD_BFDEC_SUB_PREC_MAX | 180 | 949 | 95_bigtypes.h:1080 | 95_bigtypes.h:1080（bfdecSubPrecMax()，flipB=true） | decimal-digit | indirect | measured（源码注释：measured crossover 2026-12-30） |
| MYRIAD_BFDEC_MUL_PREC_MAX | 200 | 954 | 95_bigtypes.h:1126 | 95_bigtypes.h:1126（bfdecMulPrecMax()） | decimal-digit | indirect | measured（源码注释：measured crossover 2026-12-30） |
| MYRIAD_BFDEC_DIV_PREC_MAX | 40 | 959 | 95_bigtypes.h:1138 | BigFloat fastDiv | decimal-digit | indirect | measured（源码注释：measured crossover 2026-12-30；当前默认 40（旧盘点 120/48 已过时）） |
| MYRIAD_BFDEC_EXP_DIFF_MAX | 420 | 964 | 95_bigtypes.h:1087 | BigFloat 加减大指数差 | decimal-exponent | no | unknown |
| MYRIAD_BFDEC_DC_MAX | 56 | 969 | 95_bigtypes.h:536 | BigFloat globals（编译期固定容量常量 gjbfdec::DC_MAX） | chunk | no | unknown |

## 九、CPU feature profile 档位别名（非独立数字默认值）

| 宏名 | 当前默认值（别名） | myriad.h 定义行 | 运行期读取 | 用途 | 证据来源 |
|---|---|---:|---|---|---|
| MYRIAD_PROFILE_AVX512_MIN | MYRIAD_AVX512_MIN（=256） | 991 | src/05_tuning.h:173 | avx512 profile 档位别名；未在真实 AVX512 机实测，沿用对应 legacy AVX512 宏 | conservative |
| MYRIAD_PROFILE_XOR_AVX512_MIN | MYRIAD_XOR_AVX512_MIN（=64） | 996 | src/05_tuning.h:179 | avx512 profile 档位别名；未在真实 AVX512 机实测，沿用对应 legacy AVX512 宏 | conservative |
| MYRIAD_PROFILE_SHIFT_AVX512_MIN | MYRIAD_SHIFT_AVX512_MIN（=256） | 1001 | src/05_tuning.h:184 | avx512 profile 档位别名；未在真实 AVX512 机实测，沿用对应 legacy AVX512 宏 | conservative |

## 十、代价模型系数（非离散阈值，标定参数，记录备查）

| 位置 | 源码行号 | 取值 | 说明 |
|---|---:|---|---|
| nttCostUs | src/35_mul_fast.h:2070 | 7.3e-4 | NTT 变换阶段 us/点·log2 系数（i5-12600KF 标定） |
| nttCostUs | src/35_mul_fast.h:2071 | 0.0075 | CRT 还原阶段 us/need 项系数 |
| nttCostUs | src/35_mul_fast.h:2077 | 0.62 | 并行因子中位估计（非 DISABLE_PAR 时） |
| nttWins | src/35_mul_fast.h:2085 | 1.05e-3 / 0.585 / 0.9 | Toom/Kara 对比项系数（平方 ×0.9） |
| fftWins (square) | src/35_mul_fast.h:3494-3499 | 44/87/290/620/1600/5700 us | 平方 FFT 分档实测表（N<=8192/16384/32768/65536/131072/更大） |
| fftWins (general) | src/35_mul_fast.h:3500-3506 | 100/180/320/760/2300/5600 us | 通用 FFT 分档实测表 |
| fftWins | src/35_mul_fast.h:3512 | 0.99e-3 / (1.35e-3*1.35) | 平方/通用 Karatsuba 对比项系数 |
| binMulGcd | src/50_gcd.h:1761 | 82/160/330/760/2300 us | GCD 专用 FFT 分档表（nb>=900 时启用比较） |
| binMulGcd | src/50_gcd.h:1767-1772 | 2.8e-3 / 0.94 | GCD 乘法代价拟合系数与 FFT 胜出裕量 |

## 十一、容量 / 正确性边界与其他派生参数（记录备查）

| 位置 | 源码行号 | 取值 | 说明 |
|---|---:|---|---|
| （旧版硬容量项已移除） | — | — | 当前源码未保留 `GJ_CAP_DIGITS` / `GJ_INPUT_CAP` / `GJ_RESULT_CAP` / `GJ_HARD_MAX_LIMBS` 等旧上限 |
| smallTrialPrimes | src/75_prime.h:10 | LIM=5000 | 试除/筛法小素数表上限 |
| hasSmallPrimeFactor | src/75_prime.h:279-281 | <=2000 | 试除只用到 2000，以上素数留给 nextPrime 筛 |
| nextPrime 筛 | src/75_prime.h:442 | B=1024 | 候选筛窗口大小 |
| facSmallTable | src/80_expr.h:886 | lim=4096 | 阶乘小表上限 |
| facSwingU / fac | src/80_expr.h:916 | n<=4000000 | Swing 阶乘快速路径上限 |
| combU 入口 | src/80_expr.h:1237 | n<=1000000 | comb 参数上限 |
| formatBaseRec | src/92_radix.h:278 | FORMAT_LEAF_LIMBS=20 | 任意进制格式化叶阈值（limb） |
| toom3EqWins | src/35_mul_fast.h:1276-1290 | 150..190 / 300..380 / >=450 | 嵌入式 Toom-3 胜区间（实测注释，配合 MYRIAD_TOOM_MUL_THRESH） |
| binMulGcd | src/50_gcd.h:1753 | nb>=900 | GCD 专用 FFT 门限（内联字面量） |
| kFftBits | src/35_mul_fast.h:2639 | 17 | FFT 数字位宽（正确性边界） |

## 十二、生成说明

- 本表按当前 `config/myriad_thresholds.h` 重生成：数字型集中宏 **60** 个，CPU profile 别名 **3** 个；旧版盘点中的 `GJDEC_PAR_THRESHOLD`、`GJ_CAP_DIGITS` 等在当前源码已无对应符号，不再列入。
- `MYRIAD_CUDA_MIN_LIMBS` 的单位按当前头注释更新为 NTT 变换长度（u32 字），默认 16384 桶覆盖等长操作数约 39k–79k 位。
- 新增/变更的 BigFloat 上限：`MYRIAD_BFDEC_ADD_PREC_MAX=120`、`MYRIAD_BFDEC_SUB_PREC_MAX=180`、`MYRIAD_BFDEC_MUL_PREC_MAX=200`、`MYRIAD_BFDEC_DIV_PREC_MAX=40`（旧值 120/48 已过时）。
- 运行期覆盖入口统一在 `src/05_tuning.h`（同名环境变量优先于编译期默认值；`MYRIAD_BFDEC_*` 子上限会 clamp 到 `MYRIAD_BFDEC_PREC_MAX`）。
- 回归核对：`tools/calibrate_thresholds.cpp --emit-defaults` 的宏名与默认值须与本表一致。
