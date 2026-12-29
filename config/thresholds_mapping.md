# myriad.h 阈值接入映射（当前行号 → 集中宏）

> 生成日期：2026-12-30；基线 HEAD：`59d9289`（worktree `ext-backends`，含未提交改动）。
> 配套清单：`config/thresholds_inventory.md` / `config/thresholds_inventory.json`。

## 一、当前接入方式（现状）

1. 所有编译期默认值集中在 `config/myriad_thresholds.h`（`#ifndef` 包裹，允许 `-DX=value` 编译期覆盖），由单头生成脚本内联进 `myriad.h`；`src/` 不再保留重复的 `#ifndef/#define` 阈值块。
2. 运行期统一经 `src/05_tuning.h` 的 `::myriad::tuning::RuntimeConfig` 读取：首次使用时把同名环境变量读入静态配置，热路径只读缓存，不做启动自动测量。
3. 优先级：同名环境变量 > 编译期 `-D` 宏 > CPU feature profile 档位（`avx512` 档复用 legacy AVX512 值，未实测） > 集中头默认值。
4. 单核/单线程（含 `MYRIAD_THREADS=1`）时，`05_tuning.h` 会把并行相关的 `parMin/kparMin/parseParMinK/decParMin` 自动抬高到 `1<<30`（除非环境变量显式覆盖）。
5. `MYRIAD_BFDEC_*` 的加/减/乘/除各自 prec 上限会 clamp 到 `MYRIAD_BFDEC_PREC_MAX`（`05_tuning.h:160-168`）；`MYRIAD_BFDEC_PREC_MAX` 是 BigFloat 十进制分块快路径的总开关。
6. 行号说明：下表 `myriad.h 行` 是当前单头内 `#define` 的精确行号；`调用点（src）` 列默认显示首个调用点及总数，完整列表见 `thresholds_inventory.json` 的 `call_sites`。

## 二、已具名宏映射（60 个数字型集中宏）

| 分类 | myriad.h 行 | 宏（集中头同名） | 默认值 | 访问器 / 入口 | 当前调用点（src） | 备注 |
|---|---:|---|---:|---|---|---|
| 乘法/平方 | 635 | GJ_NTT_THRESHOLD | 224 | tuning::gjNttThreshold() | 仅运行期登记（无后续调用） | 旧 GJ 命名空间 NTT 乘法路由下限（历史保留；当前源码仅运行期登记，无调用点） |
| 乘法/平方 | 640 | MYRIAD_KARA_THRESH | 48 | tuning::karaThresh() | 35_mul_fast.h:170 等 14 处 | 普通乘法 Karatsuba 递归下限 |
| 乘法/平方 | 645 | MYRIAD_SQR_KARA_THRESH | 56 | tuning::sqrKaraThresh() | 35_mul_fast.h:1246 等 3 处 | 平方 Karatsuba 递归下限 |
| 乘法/平方 | 650 | MYRIAD_TOOM_THRESH | 384 | tuning::toomThresh() | 35_mul_fast.h:1250 等 2 处 | Toom-3 切换阈值 |
| 乘法/平方 | 655 | MYRIAD_TOOM_MUL_THRESH | 560 | tuning::toomMulThresh() | 35_mul_fast.h:1141 等 3 处 | Toom-3 均衡乘上界（超过则按普通 Kara 递归） |
| 乘法/平方 | 661 | MYRIAD_TOOM4_THRESH | 1000000000 | tuning::toom4Thresh() | 35_mul_fast.h:1202 等 4 处 | Toom-4 启用阈值；默认极大值即禁用 |
| 乘法/平方 | 666 | MYRIAD_KPAR_MIN | 112 | tuning::kparMin() | 35_mul_fast.h:169 等 4 处 | Karatsuba 并行拆分下限 |
| 乘法/平方 | 671 | MYRIAD_KPAR_MAX | 220 | tuning::kparMax() | 35_mul_fast.h:169 等 4 处 | Karatsuba 并行拆分上限 |
| 乘法/平方 | 677 | MYRIAD_NTT_THRESH | 2048 | tuning::nttThresh() | 35_mul_fast.h:36 等 10 处 | NTT 路由下限；达到该规模后由代价模型决定是否走 NTT |
| 乘法/平方 | 684 | MYRIAD_FFT_THRESH | 960 | tuning::fftThresh() | 35_mul_fast.h:3477 | AVX2 double-FFT 路由下限 |
| 乘法/平方 | 690 | MYRIAD_FFT_MAX_N | 262144 | tuning::fftMaxN() | 35_mul_fast.h:2650 等 5 处 | 17-bit 数字精确性上界，超出回退 NTT/Toom |
| 乘法/平方 | 695 | GJ_MPN_KARA_TH | 24 | tuning::gjMpnKaraTh() | 仅运行期登记（无后续调用） | MPN 内部模乘 Karatsuba 阈值（源码内名 KARA_TH；历史保留；当前源码仅运行期登记） |
| 除法 | 704 | GJ_BZ_THRESHOLD | 2000 | tuning::gjBzThreshold() | 仅运行期登记（无后续调用） | Burnikel-Ziegler 除法门限（历史保留；当前源码仅运行期登记） |
| 除法 | 709 | GJ_BZ_BASE | 32 | tuning::gjBzBase() | 仅运行期登记（无后续调用） | BZ 基（参数，非切换阈值；历史保留；当前源码仅运行期登记） |
| 除法 | 714 | MYRIAD_BZ_BASE | 131 | tuning::bzBase() | 40_divmod.h:800 等 3 处 | gjdiv 分治除法 BZ 基 |
| 除法 | 719 | GJ_DIVNEWTON_MIN | 2000 | tuning::gjDivNewtonMin() | 仅运行期登记（无后续调用） | Newton 迭代除法最小规模（历史保留；当前源码仅运行期登记） |
| 除法 | 724 | MYRIAD_DIV_DC_MIN | 48 | tuning::divDcMin() | 40_divmod.h:1576 | 分治除法最小规模 |
| GCD | 733 | MYRIAD_EGCD_HALF_STOP | 192 | tuning::egcdHalfStop() | 50_gcd.h:1494 等 3 处 | 半 GCD 递归停止规模 |
| GCD | 738 | MYRIAD_EGCD_HALF_MIN | 2300 | tuning::egcdHalfMin() | 50_gcd.h:1494 | 半 GCD 加速启用下限 |
| GCD | 743 | MYRIAD_EGCD_HALF_NUM | 52 | tuning::egcdHalfNum() | 50_gcd.h:1946 | 半 GCD 缩减目标分子（/DEN） |
| GCD | 748 | MYRIAD_EGCD_HALF_DEN | 100 | tuning::egcdHalfDen() | 50_gcd.h:1946 | 半 GCD 缩减目标分母 |
| GCD | 753 | MYRIAD_HGCD_BASE | 192 | tuning::hgcdBase() | 50_gcd.h:2230 等 2 处 | hgcd 基数/停止规模 |
| GCD | 759 | MYRIAD_HGCD_ONE_STEP_MIN | 1950 | tuning::hgcdOneStepMin() | 50_gcd.h:2383 | 单步 hgcd 启用下限 |
| GCD | 766 | MYRIAD_HGCD_FIXED_SWITCH | 2190 | tuning::hgcdFixedSwitch() | 50_gcd.h:2382 等 4 处 | 固定 Lehmer 尾切换点；src/50_gcd.h:2445 仍有内联字面量 2190 待替换（2200 为模板容量非阈值）；50_gcd.h:2445 仍有内联字面量 2190 待替换 |
| GCD | 771 | MYRIAD_HGCD_ONE_NUM | 3 | tuning::hgcdOneNum() | 50_gcd.h:2387 | 单步缩减目标分子（/DEN），~0.75n |
| GCD | 776 | MYRIAD_HGCD_ONE_DEN | 4 | tuning::hgcdOneDen() | 50_gcd.h:2387 | 单步缩减目标分母 |
| GCD | 781 | MYRIAD_HGCD_TARGET_NUM | 54 | tuning::hgcdTargetNum() | 50_gcd.h:2422 | hgcd 主循环缩减目标分子（/DEN） |
| GCD | 786 | MYRIAD_HGCD_TARGET_DEN | 100 | tuning::hgcdTargetDen() | 50_gcd.h:2422 | hgcd 主循环缩减目标分母 |
| GCD | 791 | MYRIAD_GCD_FIXED_MAX | 4380 | tuning::gcdFixedMax() | 50_gcd.h:2402 等 2 处 | GCD 固定尾部分派上界 |
| 并行 | 800 | MYRIAD_PAR_MIN | 200 | tuning::parMin() | 35_mul_fast.h:739 等 11 处 | 通用并行下限 |
| 并行 | 805 | MYRIAD_PAR_MAX | 1500 | tuning::parMax() | 35_mul_fast.h:739 等 8 处 | 通用并行上限 |
| 并行 | 810 | MYRIAD_PARSE_PAR_MIN_K | 10 | tuning::parseParMinK() | 45_decimal_io.h:67 | 字符串解析并行下限（k：2^k 个 19 位块） |
| 并行 | 815 | MYRIAD_DEC_PAR_MIN | 160 | tuning::decParMin() | 45_decimal_io.h:270 | 十进制格式化并行下限 |
| 解析/格式化 | 824 | MYRIAD_PARSE_LEAF | 6 | tuning::parseLeaf() | 45_decimal_io.h:56 | 解析递归叶阈值（k） |
| 解析/格式化 | 829 | MYRIAD_DEC_LEAF | 20 | tuning::decLeaf() | 45_decimal_io.h:246 | 格式化递归叶阈值 |
| 解析/格式化 | 835 | DEC_REC_MIN_CHUNKS | 3 | tuning::decRecMinChunks() | 45_decimal_io.h:246 | 十进制格式化递归下限 chunks<=3（已接入 decRecMinChunks() 运行期配置） |
| SIMD | 844 | MYRIAD_SSE2_MIN | 64 | tuning::sse2Min() | 10_limb_kernel.h:777 等 6 处 | SSE2 加/减下限 |
| SIMD | 849 | MYRIAD_AVX2_MIN | 1024 | tuning::avx2Min() | 10_limb_kernel.h:776 等 2 处 | AVX2 加/减下限 |
| SIMD | 854 | MYRIAD_AVX512_MIN | 256 | tuning::avx512Min() | 10_limb_kernel.h:775 等 2 处 | AVX512 加/减下限 |
| SIMD | 859 | MYRIAD_NEON_MIN | 64 | tuning::neonMin() | 10_limb_kernel.h:780 等 4 处 | ARM64 NEON 加/减下限（保守值，未在真机实测） |
| SIMD | 864 | MYRIAD_XOR_SSE2_MIN | 32 | tuning::xorSse2Min() | 10_limb_kernel.h:800 | SSE2 xor 下限 |
| SIMD | 869 | MYRIAD_XOR_AVX1_MIN | 32 | tuning::xorAvx1Min() | 10_limb_kernel.h:799 | AVX1 xor 下限 |
| SIMD | 874 | MYRIAD_XOR_AVX2_MIN | 64 | tuning::xorAvx2Min() | 10_limb_kernel.h:798 | AVX2 xor 下限 |
| SIMD | 879 | MYRIAD_XOR_AVX512_MIN | 64 | tuning::xorAvx512Min() | 10_limb_kernel.h:797 | AVX512 xor 下限 |
| SIMD | 884 | MYRIAD_XOR_NEON_MIN | 32 | tuning::xorNeonMin() | 10_limb_kernel.h:803 | ARM64 NEON xor 下限（保守值，未在真机实测） |
| SIMD | 889 | MYRIAD_SHIFT_SSE2_MIN | 64 | tuning::shiftSse2Min() | 仅运行期登记（无后续调用） | SSE2 移位下限（当前源码仅运行期登记，无调用点） |
| SIMD | 894 | MYRIAD_SHIFT_AVX2_MIN | 1024 | tuning::shiftAvx2Min() | 10_limb_kernel.h:810 等 2 处 | AVX2 移位下限 |
| SIMD | 899 | MYRIAD_SHIFT_AVX512_MIN | 256 | tuning::shiftAvx512Min() | 10_limb_kernel.h:809 等 2 处 | AVX512 移位下限 |
| SIMD | 904 | MYRIAD_SHIFT_NEON_MIN | 64 | tuning::shiftNeonMin() | 10_limb_kernel.h:813 等 2 处 | ARM64 NEON 移位下限（保守值，未在真机实测） |
| GPU | 913 | GJ_CUDA_MIN_LIMBS | 4096 | tuning::gjCudaMinLimbs() | 仅运行期登记（无后续调用） | 旧 GJ 命名空间 GPU 乘法下限（历史保留；当前源码仅运行期登记） |
| GPU | 918 | GJ_CUDA_BATCH_MAX | 32 | tuning::gjCudaBatchMax() | 仅运行期登记（无后续调用） | 旧 GJ 命名空间批量接口分批上限（历史保留；当前源码仅运行期登记） |
| GPU | 925 | MYRIAD_CUDA_MIN_LIMBS | 16384 | tuning::cudaMinLimbs() | 35_mul_fast.h:3760 等 2 处 | GPU 乘法自动分流的最小 NTT 变换长度 n（2 的幂 u32 字）；n=16384 桶覆盖等长操作数约 39k–79k 位，20k 落 n=8192 回退 CPU；单位是 NTT 变换长度 n（2 的幂 u32 字），不是 limb |
| GPU | 930 | MYRIAD_CUDA_BATCH_MAX | 32 | tuning::cudaBatchMax() | 85_gpu_runtime.h:189 | 批量接口分批上限 |
| BigFloat | 939 | MYRIAD_BFDEC_PREC_MAX | 200 | tuning::bfdecPrecMax() | 95_bigtypes.h:1010 等 5 处 | 快路径 prec 总上限，同时为加/减/乘/除各子 cap 的主开关（子 cap 被 clamp 到该值）；总开关，子上限被 clamp 到该值 |
| BigFloat | 944 | MYRIAD_BFDEC_ADD_PREC_MAX | 120 | tuning::bfdecAddPrecMax() | 95_bigtypes.h:1080 | BigFloat 十进制分块快路径加法 prec 上限 |
| BigFloat | 949 | MYRIAD_BFDEC_SUB_PREC_MAX | 180 | tuning::bfdecSubPrecMax() | 95_bigtypes.h:1080 | BigFloat 十进制分块快路径减法 prec 上限 |
| BigFloat | 954 | MYRIAD_BFDEC_MUL_PREC_MAX | 200 | tuning::bfdecMulPrecMax() | 95_bigtypes.h:1126 | BigFloat 十进制分块快路径乘法 prec 上限 |
| BigFloat | 959 | MYRIAD_BFDEC_DIV_PREC_MAX | 40 | tuning::bfdecDivPrecMax() | 95_bigtypes.h:1138 | 十进制分块快路径除法 prec 上限；当前默认 40 |
| BigFloat | 964 | MYRIAD_BFDEC_EXP_DIFF_MAX | 420 | tuning::bfdecExpDiffMax() | 95_bigtypes.h:1087 | 加减时指数差超过则回退通用路径（功能/性能门限） |
| BigFloat | 969 | MYRIAD_BFDEC_DC_MAX | 56 | 编译期常量 `gjbfdec::DC_MAX` | 95_bigtypes.h:536 | 固定容量 10^8 块数（容量边界，非性能阈值） |

## 三、CPU feature profile 档位别名（3 个）

| 宏名 | myriad.h 行 | 默认别名（解析值） | 运行期读取 | 备注 |
|---|---:|---|---|---|
| MYRIAD_PROFILE_AVX512_MIN | 991 | MYRIAD_AVX512_MIN（=256） | src/05_tuning.h:173 | 未在真实 AVX512 机实测；tierValue 读取 |
| MYRIAD_PROFILE_XOR_AVX512_MIN | 996 | MYRIAD_XOR_AVX512_MIN（=64） | src/05_tuning.h:179 | 未在真实 AVX512 机实测；tierValue 读取 |
| MYRIAD_PROFILE_SHIFT_AVX512_MIN | 1001 | MYRIAD_SHIFT_AVX512_MIN（=256） | src/05_tuning.h:184 | 未在真实 AVX512 机实测；tierValue 读取 |

## 四、尚未纳入集中宏的内联字面量 / 辅助项（当前状态）

| 位置 | 现状 | 处理 |
|---|---|---|
| `src/50_gcd.h:2445` | `if (mx <= 2190) return gcdLehmerFixed<2200>(a, b);` | `2190` 仍为内联字面量，数值与 `MYRIAD_HGCD_FIXED_SWITCH` 默认一致；`2200` 是模板容量不是阈值。后续改动可把 2190 替换为 `hgcdFixedSwitch()`（注意同时保留 `<2200>` 容量）。 |
| `src/50_gcd.h:1753` | `nb >= 900`（GCD 专用 FFT 门限） | 仍为内联字面量，未提宏；在 inventory 中记为 auxiliary 参数。 |
| `src/35_mul_fast.h:1276-1290` | toom3EqWins 的实测胜出区间 150–190 / 300–380 / ≥450 | 实测注释表，配合 `MYRIAD_TOOM_MUL_THRESH` 使用；不是独立集中宏。 |
| `src/35_mul_fast.h:2070-2085`、`3475-3512`、`src/50_gcd.h:1761-1772` | NTT/FFT/binMulGcd 代价模型系数与分档表 | 标定参数，不纳入集中宏；见 inventory 第十节。 |
| `src/75_prime.h`、`src/80_expr.h`、`src/92_radix.h`、`src/35_mul_fast.h:2639` | 小素数表 LIM=5000 / 试除 2000 / 筛窗 1024、fac 4096/4e6、comb 1e6、`FORMAT_LEAF_LIMBS=20`、`kFftBits=17` | 容量/正确性/派生参数，不纳入集中宏；见 inventory 第十一节。旧版 `GJ_CAP_*`、`GJ_HARD_MAX_LIMBS` 等硬容量项在当前源码已不存在。 |
| `src/95_bigtypes.h:1080/1126/1138` | `fastAdd` 按 `flipB` 选 `bfdecSubPrecMax()/bfdecAddPrecMax()`；`fastMul` 用 `bfdecMulPrecMax()`；`fastDiv` 用 `bfdecDivPrecMax()` | 已全部接入访问器，不再有 `p > 120` 的除法旧写法；默认分别为 ADD=120、SUB=180、MUL=200、DIV=40，且都受 `bfdecPrecMax()` 总开关约束。 |
| `src/50_gcd.h:2382/2400/2417/2418` | `hgcdFixedSwitch()` 已替换 4 处；`50_gcd.h:2445` 仍是字面量 2190 | 见上；旧版文档里 25090/25112/25126/25130 行号已过时。 |
| `src/45_decimal_io.h:246` | `DEC_REC_MIN_CHUNKS` 经 `decRecMinChunks()` 接入 | 旧版“chunks <= 3 内联字面量”已过时，现已走运行期配置。 |

## 五、运行期环境变量覆盖清单

- 除 `MYRIAD_BFDEC_DC_MAX`（编译期固定容量常量 `gjbfdec::DC_MAX`，无运行期入口）外，其余 59 个数字宏均有同名环境变量入口（`src/05_tuning.h:124–189` 附近；个别宏有默认兜底，如 `MYRIAD_EGCD_HALF_DEN` 为 100）。
- `MYRIAD_PROFILE=legacy|avx512|generic` 选择 profile 档位；未识别值回退自动探测（AVX512 探测到则 avx512，否则 legacy；ARM/RISC-V 为 generic）。
- `MYRIAD_BFDEC_*` 子上限环境变量若大于 `MYRIAD_BFDEC_PREC_MAX`，运行期仍会被 clamp 到总上限。
- `MYRIAD_CUDA_MIN_LIMBS` 环境变量单位为 NTT 变换长度 `n`（2 的幂 u32 words），默认 16384 对应等长操作数约 39k–79k 位；20k 位落在 n=8192 桶回退 CPU。
- 回归核对：`tools/calibrate_thresholds.cpp --emit-defaults` 输出的宏名和默认值应与本表及 `config/myriad_thresholds.h` 完全一致（含 3 个 profile 别名）。
