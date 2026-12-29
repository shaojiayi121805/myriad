# 测试说明

本仓库的测试分为三类：

1. **不依赖 GMP 的基础测试**：`tests/test_basic.cpp`、`tests/test_bigtypes.cpp`、`tests/verify_big.cpp`、`tests/verify_fft.cpp`、`tests/verify_radix.cpp`，以及运行期分派/自适应冒烟 `tests/test_dispatch.cpp`、CPU 分档 `tests/test_profiles.cpp`、离线 GPU 选择器 `tests/gpu_selector_test.cpp`、回归 `tests/test_regressions.cpp`、fuzz 回归 A 组 `tests/test_fuzz_regressions.cpp`、ARM64 NEON 对拍 `tests/test_neon_arm64.cpp`（非 ARM64 上自动 skip；以上均不依赖 CUDA 与 GMP，可在无 GPU 的 CI 中运行）。
2. **需要 GMP 的对拍测试**：`tests/random_gmp_test.cpp`、`tests/verify_small.cpp`（依赖 GMP 参考值，并使用 `benchmarks/gmp_c_hotpath.h`）、fuzz 回归 B 组 `tests/test_fuzz_regressions_b.cpp`、BigFloat 评审回归 `tests/test_bigfloat_review.cpp`（含 8 线程并发读压测），以及部分基准程序。
3. **需要本机 CUDA 的 GPU 压力与回归测试**：`tests/gpu_stress.cpp`、`tests/gpu_transition_test.cpp`（需 `myriad_cuda.cu` 编译出的动态库与 GMP，只在本机 RTX 5060 上运行，不进入 GitHub 托管 runner CI）。`gpu_transition_test.cpp` 专门覆盖 NTT 长度切换后的旋转因子表重建竞态回归，可用 `MYRIAD_CUDA_FORCE_MPS=1` 强制 legacy 回退路径验证。

> 建议在纯 ASCII 路径的临时目录中编译产物，避免部分 Windows 链接器对中文路径的兼容问题。

## 编译与运行（Linux / MinGW 示例）

```bash
# 基础测试（以单线程口径为例）
g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I . tests/test_basic.cpp -o test_basic
./test_basic

g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I . tests/test_bigtypes.cpp -o test_bigtypes
./test_bigtypes

g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I . tests/verify_big.cpp -o verify_big
./verify_big

g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I . tests/verify_fft.cpp -o verify_fft
./verify_fft

g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I . tests/verify_radix.cpp -o verify_radix
./verify_radix

# 运行期分派/自适应冒烟（不依赖 GMP）
g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I . tests/test_dispatch.cpp -o test_dispatch
for be in auto scalar sse2 avx1 avx2 avx512; do
    MYRIAD_FORCE_BACKEND=$be MYRIAD_THREADS=1 MYRIAD_MAX_THREADS=4 ./test_dispatch
done

# 离线 GPU 选择器测试（不依赖 CUDA/GMP，可在任意平台运行）
g++ -O2 -std=c++11 -I . tests/gpu_selector_test.cpp -o gpu_selector_test
./gpu_selector_test

# 回归测试（不依赖 GMP/CUDA，覆盖模幂栈表与素数幂截断路径）
g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I . tests/test_regressions.cpp -o test_regressions
./test_regressions

# fuzz 回归 A 组（不依赖 GMP：素数判定/nextPrime、偶数模 powMod）
g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I . tests/test_fuzz_regressions.cpp -o test_fuzz_regressions
./test_fuzz_regressions

# CPU 分档（不依赖 GMP）
g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I . tests/test_profiles.cpp -o test_profiles
./test_profiles

# ARM64 NEON 内核（仅在 aarch64+NEON 上真跑，其它架构 skip）
g++ -O2 -std=c++11 -DMYRIAD_DISABLE_PAR=1 -I . tests/test_neon_arm64.cpp -o test_neon_arm64
./test_neon_arm64

# 需要 GMP（把 $GMP_PREFIX 换成本机 GMP 安装前缀）
g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I . \
    -I "$GMP_PREFIX/include" tests/random_gmp_test.cpp "$GMP_PREFIX/lib/libgmp.a" -o random_gmp_test
./random_gmp_test

g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I . \
    -I "$GMP_PREFIX/include" tests/verify_small.cpp "$GMP_PREFIX/lib/libgmp.a" -o verify_small
./verify_small

# fuzz 回归 B 组（需要 GMP：Karatsuba/Toom 乘法、divmod BZ arena、半 GCD、egcd/modInverse）
g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I . \
    -I "$GMP_PREFIX/include" tests/test_fuzz_regressions_b.cpp "$GMP_PREFIX/lib/libgmp.a" -o test_fuzz_regressions_b
./test_fuzz_regressions_b

# BigFloat 评审回归（需要 GMP：toDouble/str 往返/极端指数/大精度除法/并发读）
g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I . \
    -I "$GMP_PREFIX/include" tests/test_bigfloat_review.cpp "$GMP_PREFIX/lib/libgmp.a" -o test_bigfloat_review
./test_bigfloat_review

```

## 本次发布实际验证结果

环境：Windows x64 + MinGW-w64 g++ 16.2.0，GMP 6.2.1；日志在 `tests/logs/`（统一头运行日志以 `unified_` 为前缀）。

| 测试 | 结果 |
|---|---|
| `test_basic` | `all basic checks passed (15 checks)` |
| `test_bigtypes` | `checks=95 fails=0` |
| `test_dispatch` | 后端矩阵（`auto/scalar/sse2/avx1/avx2/avx512`）+ 阈值覆盖 + 单线程自适应：全部通过（`tests/logs/adaptive_dispatch_local_20261227.log`） |
| `gpu_selector_test` | `checks=19 fail=0`（离线选择器，`MYRIAD_ENABLE_CUDA=0`；含零操作数与 size_t 溢出用例，`tests/logs/gpu_selector_local_20261227.log` 为 15 项历史版本） |
| `random_gmp_test` | `checks=14328 fails=0` |
| `verify_small` | `VERIFY_SMALL_TOTAL total=12 fail=0` |
| `verify_big` | `VERIFY_BIG total=68 fail=0` |
| `verify_fft` | `VERIFY_FFT_TOTAL total=78 fail=0` |
| `verify_radix` | `VERIFY_RADIX total=840 fail=0` |
| `gpu_stress`（需本机 CUDA） | 2026-12-30 优化后单轮 `total=1924 fail=0 gpuErr=55`（新增批量零操作数用例）；历史留存 11 轮 × 1921 对拍 = 21,131 对拍 `fail=0`（`benchmarks/results/gpu_stress_20261227.log`）；历史 2 次间歇不一致（原始失败日志未留存）已按同签名复现并定位为旋转因子表重建竞态，修复后复测 `fail=0` |
| `gpu_transition_test`（需本机 CUDA） | legacy 回退路径 500 轮 / 1000 对拍 `fail=0`；默认 fast 路径 500 轮 / 1000 对拍 `fail=0`（`tests/logs/gpu_transition_local_20261227.log`） |
| `test_regressions` | 模幂栈表正确性 + 素数幂 >u64 不截断：`9 checks pass`（无 GMP/CUDA） |
| `test_fuzz_regressions` | 素数判定/nextPrime、偶数模 powMod 回归：`checks=24 failed=0`（无 GMP） |
| `test_fuzz_regressions_b` | Karatsuba/Toom 乘法、divmod BZ arena、半 GCD、egcd/modInverse：`289 checks` 全过（需 GMP） |
| `test_bigfloat_review` | BigFloat 评审回归（含 8 线程并发读）：`checks=1724 fails=0`（需 GMP） |
| `test_profiles` | CPU 分档解析：`profile checks passed`（无 GMP） |
| `test_neon_arm64` | ARM64 runner 真机：`6936 checks 0 fail`；x86 上按预期 skip |

2026-12-28 合并本轮修复后的 main 全量回归（Windows x64，Zig/clang 22，`-O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1`，日志 `tests/logs/merged_main_full_tests_20261228.log`）：`test_basic`/`test_bigtypes`/`test_regressions`/`test_profiles`/`test_fuzz_regressions`/`test_bigfloat_review`/`test_fuzz_regressions_b`/`gpu_selector_test`/`verify_small`/`verify_big`/`verify_fft`/`verify_radix`/`random_gmp_test` 与 `test_dispatch` 后端矩阵（auto/scalar/sse2/avx1/avx2/avx512→回退 avx2/neon→回退 scalar）全部 `rc=0`，`ALL_OK=True`；`test_neon_arm64` 在 x86 上按预期 skip（ARM64 真机结果见上）。

2026-12-28 云测剩余缺陷复核与修复（Windows x64 MinGW g++ 16.2.0，`-O2 -std=c++11 -DMYRIAD_DISABLE_PAR=1`，日志 `tests/logs/merged_fix_ghcrash_tests_20261228.log`）：BUG H（18-bit FFT 分块在大操作数平方/乘积上的舍入错误）已修，改后 31 个原始 `mul` finding 全部通过，新增 `checkFftSquareOnes` 守卫；BUG G（Isqrt 完全平方数偏小）经复核根因即已合并的 Toom-3 `x=-1` 清零修复，新增 8 个云端用例与边界守卫；gcd `BZ arena overflow` CRASH 经复核已随 BUG D 的 `3*na` 容量修复解决，新增 `seed=1247389853 iter=1` 复刻守卫。合并后 `test_basic`（15）、`test_bigtypes`（95）、`test_regressions`（668）、`test_fuzz_regressions`（24）、`test_profiles`、`test_dispatch` 与 GMP 对拍 `test_fuzz_regressions_b`（292）、`verify_fft`（78）、`verify_small`（12）、`verify_big`（68）、`verify_radix`（840）、`test_bigfloat_review`（1724）、`random_gmp_test`（14328）全部 `rc=0`；`myriad.h --check` 一致。

2026-12-28 旧 MinGW 兼容与纯 ASCII 单头（日志 `tests/logs/fix_oldmingw_ascii_20261228.log`）：`myriad.h` 改为纯 ASCII、无 BOM（与 GMP 同策略：ASCII 在 UTF-8、GBK 及编译器默认输入字符集下解码一致，调用方源码编码不再影响包含），`scripts/build_single_header.py` 生成与 `--check` 强制校验纯 ASCII，发现非 ASCII 即报错；`src/` 与 `config/` 中进入单头的注释和运行期字符串已改为 ASCII 英文（`src/80_expr.h`、`src/86_gpu_adaptive.h` 等），`tests/gpu_selector_test.cpp` 的原因断言相应更新。`src/00_prelude.h` 将 FLS 按 `_WIN32_WINNT >= 0x0600` 门控，旧宏下退回 `TlsAlloc/TlsGetValue/TlsSetValue`；`src/35_mul_fast.h`、`src/45_decimal_io.h` 将 `GetLogicalProcessorInformationEx`/`EfficiencyClass` 按 `_WIN32_WINNT >= 0x0601` 门控，旧宏下退回 `GetLogicalProcessorInformation`。单进程轻量验证：Dev-C++ TDM-GCC 4.9.2（默认 `_WIN32_WINNT=0x0502`）对含中文注释的极小 cpp 分别以 `-finput-charset=GBK`、`-finput-charset=UTF-8` 编译并运行 `Pow("2","1000")` 均成功（`rc=0`，结果 302 位）；当前 g++ 16.2.0 同样两种输入字符集各一次均成功（`rc=0`）；`gpu_selector_test` 15 checks / 0 fail；`myriad.h --check` 通过（1078548 bytes，纯 ASCII，无 BOM）。按用户要求（避免本机高负载），本轮改动后未再启动全量回归或并行/多进程构建，此前全量基线见上一段。

额外构建冒烟：

- 默认并行构建（不加 `-DMYRIAD_DISABLE_PAR=1`）运行 `test_basic`：通过（15 checks）；`MYRIAD_THREADS=1` 下同样通过。
- `-DGJ_DISABLE_WIN_ASM=1` 运行 `test_basic`：通过（15 checks）。
- `tests/test_dispatch.cpp` 运行期后端/阈值/单线程自适应矩阵（`MYRIAD_FORCE_BACKEND=auto/scalar/sse2/avx1/avx2/avx512`，配合 `MYRIAD_NTT_THRESH=4096`、`MYRIAD_SSE2_MIN=48`、`MYRIAD_CUDA_MIN_LIMBS=8192`、`MYRIAD_THREADS=1`、`MYRIAD_MAX_THREADS=4`）：全部通过；本机 i5-12600KF 无 AVX-512，强制 `avx512` 按设计回退到 `avx2`。
- 早期实验性十进制内核已从主分支移除；原来的 `-DGJ_DECIMAL_KERNEL=1` 编译失败记录不再适用当前源码。

### CI（GitHub Actions，`.github/workflows/ci.yml`）

- 作业（主工作流 `ci.yml`）：Linux GCC（全量测试 + 强制后端/阈值覆盖矩阵 + 单线程自适应 + 单头一致性校验）、Linux Clang、ASan+UBSan、Windows MinGW（MSYS2）、ARM64（`ubuntu-24.04-arm`，自 2026-12-28 起为**阻断作业**，实跑 `test_neon_arm64`/标量回退与 NEON 微基准）。2026-12-28 起 Linux GCC 与 Windows MinGW 作业新增 `test_fuzz_regressions`、`test_profiles`、`test_fuzz_regressions_b`、`test_bigfloat_review`，Clang 与 ASan+UBSan 作业新增 `test_fuzz_regressions`、`test_profiles`，ARM64 作业新增 `test_fuzz_regressions`、`test_profiles`。
- macOS 作业单独位于 `.github/workflows/macos-ci.yml`（`macos-15-intel`）：**离开主 CI 不代表通过**。GitHub 托管 macOS runner 自 2026-11 起容量紧张，本仓库此前 6 次尝试（run `52104668480`/`52108896748`/`52113276962` 用 `macos-latest`，`52115200491`/`52119854429` 用 `macos-15-intel` 含 1 次 rerun，`52127095514` 试验 `continue-on-error`）全部在排队 15 分钟后被取消（`runner_id=0`、`steps=[]`，annotation："The job was not acquired by Runner of type hosted even after multiple attempts"）。实测 `continue-on-error` 对被取消的作业无效（该 run 结论仍为 failure），故拆为独立工作流：runner 可用时照常产出真实 macOS 结果；未获得 runner 时该工作流显示 cancelled，**macOS 属“未验证”**，待托管 runner 可用或接入自托管 macOS runner 后重跑。
- 单头校验：`python3 scripts/build_single_header.py --check`。
- 强制后端矩阵（`MYRIAD_FORCE_BACKEND=auto|scalar|sse2|avx1|avx2|avx512`）验证的是**运行期分派与回退逻辑**，不等于在对应 ISA 硬件上的性能实测。
- 运行记录（如实）：run `52104668480`（`8fcb838`）、`52108896748`（`295f99e`）、`52113276962`（`1d10b44`）、`52115200491`（`1eb1b4e`）、`52119854429`（`25887f8`）中，Linux GCC、Linux Clang、ASan+UBSan、Windows MinGW、Linux ARM64 五个作业均成功，macOS 均 cancelled（见上）。拆分为独立工作流后：主工作流 `CI` run `52129147657`（`1980927`）5 个作业全部 success；独立 `macOS CI (best-effort)` run `52129147666` 仍 cancelled（排队 15 分钟未获 runner）——**macOS 仍属未验证**。最新状态以仓库 Actions 页为准。

## 编译警告说明

早期 g++ 16.2.0 在 `-O2` 下曾对头文件内 `powModWithCtxTo` 的栈上窗口表给出一次 `-Wstringop-overread` 告警（`tab[32*32]` 一维扁平下标静态分析误报，归档于 `tests/logs/unified_test_basic.build.log`）。本轮已将该栈表改为二维 `u64 tab[TS][32]` 并对窗口槽位做显式边界标注，行为不变；zig/clang 与 g++ 11.4 复核未复现该告警，其余未使用变量/符号比较等存量告警不在本轮处理范围。

## 基准程序

- `benchmarks/bench_final.cpp`：目标负载 4 轮交替基准（本库 vs GMP）；串行构建加 `-DMYRIAD_DISABLE_PAR=1`，线程池构建省略该宏。需要 GMP 与 `benchmarks/gmp_c_hotpath.h`。
- `benchmarks/bench_gmp_base.cpp`：GMP 基线采样程序。
- `benchmarks/bench_highlevel_gmp.cpp`：高层类型 (BigRat/BigFloat) 与 GMP 的对比基准。
- `benchmarks/gpu_bench.cpp`：GPU 单次延迟与批量吞吐基准；需要 `myriad_cuda.cu` 编译出的动态库及 GMP。
- `tools/calibrate_thresholds.cpp`（脚本 `scripts/run_calibrate.ps1`）：独立阈值标定程序，输出人读表 / `--csv` / `--emit-header`；本机结果见 `benchmarks/results/thresholds_calibration_20261227.log` / `.csv`。
- `tests/soak_24h.cpp`（脚本 `scripts/run_soak_24h.ps1`）：单线程绑核 24h 差分 soak（不依赖 GMP），是否通过以日志出现 `SOAK_END` 且 `fail=0` 为准；本仓库目前没有 24h 完整通过记录（60 秒冒烟：43,963 轮 / 5,231,597 次自检 / `fail=0`）。脚本默认把日志写到 `$env:TEMP`，构建目录也使用 `$env:TEMP` 下的 ASCII 子目录（可用 `-Log`/`-Exe` 覆盖）。
- `tests/test_24h.cpp`：自包含 24H 边界 + 分层随机不变量套件（纯 ASCII，默认 CPU 不依赖 GMP/CUDA）。默认运行 24 小时：先执行定向边界用例（0/±1/单 limb、进位借位、非对称全 1 乘/平方、Karatsuba/Toom/FFT/NTT 阈值附近、divmod 大小除数与 BZ arena、gcd/egcd/modInverse 2191 limbs 半 GCD 边界、powMod 偶数模 v2≥65、Fermat 数 / nextPrime、Isqrt 完全平方数及平方±1、进制 2–36、BigRat/BigFloat 边界），随后主循环按分层调度器运行：默认边界/对抗输入 ≥35%（全1、非对称、阈值±1、完全平方、Fermat、v2 边界、2191 limbs、BZ 边界等）、阈值/过渡带 ≥15%、其余随机；汇总打印 `boundary_iters/threshold_iters/random_iters` 与实际比例，默认 strict 断言实际比例低于目标判 FAIL（可用 `--boundary-ratio`、`--threshold-ratio` 调整，`--no-strict-ratios` 仅供诊断短跑）。控制参数 `--hours`/`--minutes`/`--seconds`/`--seed`/`--progress-sec`/`--max-iters`，`Ctrl+C`/SIGTERM 立即打印统计，结束输出 `RESULT=PASS|FAIL`、`checks`、`fail`、`seed`、`iterations`、`elapsed_s`、分类比例与扩展计数，有失败打印最小输入并返回非零。
  - **扩展严格 opt-in**：默认不开启时只打印 `CUDA_SKIP`/`PARALLEL_SKIP`/`BACKENDS_SKIP`，绝不初始化 GPU。`--cuda`（或 `MYRIAD_24H_CUDA=1`）仅在 `-DMYRIAD_ENABLE_CUDA=1` 并链接 `myriad_cuda` 后端时真正运行；未编入 CUDA 时打印 `CUDA_SKIP=not_compiled` 后继续；已编入 CUDA 且显式 `--cuda` 时，设备不可用或主循环/定向后 `cuda_kernel_ops==0` 均判 FAIL（不静默跳过）。开启后主循环每轮按 8 个阶段调度 CUDA 运算，结果立即与 CPU 基准逐 limb/逐位比对，统计 `ext_ops/ext_fallbacks` 及独立分类计数：`cuda_kernel_ops`、`cuda_warp_tail_ops`（warp 分歧/非整 warp 尾部、奇数块、多块尾块）、`cuda_shared_boundary_ops`（shared memory 边界）、`cuda_capacity_boundaries`（`maxNttLog±1`/超限回退）、`cuda_batch_boundaries`/`cuda_batch_ops`（batch 上限/尾块）、`cuda_fastpath_switches`（fastpath↔fallback 切换）、`cuda_minlimb_boundaries`（`MYRIAD_CUDA_MIN_LIMBS` 边界）、`cuda_selector_fallbacks`。`--parallel`（或 `MYRIAD_24H_PARALLEL=1`）在非 `-DMYRIAD_DISABLE_PAR=1` 构建下于主循环按阶段运行并行 `parallelFor` 与阈值边界乘/平方并立即对拍；`--backends LIST`（或 `MYRIAD_24H_BACKENDS`）按序列出 `auto,scalar,sse2,avx1,avx2,avx512` 逐个子进程检查当前活跃后端与 SIMD 内核（顺序执行、非并行构建）。**默认构建不包含 JIT，也不伪造、不声称执行 JIT**；`agent/ext-backends` 分支在 `extensions/isa_jit/` 下提供了 opt-in 的 GJ-ISA/JIT/IR 扩展（JIT 引擎/VM 包装路径实测更慢，已回退，不接入生产分派），仅在 `-DMYRIAD_24H_ENABLE_ISA_JIT=1` 且 `--ext-backends isa,jit` 时才运行；扩展入口独立。
  - **扩展后端 opt-in（`--ext-backends`）**：`--ext-backends LIST`（或 `MYRIAD_24H_EXT_BACKENDS`），名字 `opencl,hip,sycl,metal,isa,jit`。默认不请求时只打印 `EXT_BACKENDS_SKIP=not_requested (use --ext-backends opencl,hip,sycl,metal,isa,jit)`，不初始化任何扩展后端。请求项未编译（`ext_backend.<name>.available`）、不可用、或 `ext_backend_ops==0` 均判 FAIL（不静默跳过）；汇总新增 `ext_backend_checks/ext_backend_fail/ext_backend_ops`。GPU 扩展在 `iter%8==0` 对 128–256 limb 随机乘逐 limb 对拍；ISA/JIT 在 `iter%8==4`（需 `-DMYRIAD_24H_ENABLE_ISA_JIT=1` 编译，默认 0）。本地验证（2026-12-29，Windows g++ 16.2.0）：默认 `--seconds 1 --no-strict-ratios --seed 0x1234` → `RESULT=PASS`、`ext_backend_checks=0`；默认构建 `--ext-backends opencl` 或 `isa` → FAIL（未编译，符合预期）；`-DMYRIAD_ENABLE_OPENCL=1` + `tests/stub_gpu_backends.cpp` `--seconds 5 --max-iters 16 --ext-backends opencl` → iter=8 FAIL（stub 返回 -3，符合预期）；`-DMYRIAD_ENABLE_OPENCL=1` + 真实 `extensions/opencl/myriad_opencl.cpp` 仅编译通过（**未在本机 GPU 运行该路径**）；`-DMYRIAD_24H_ENABLE_ISA_JIT=1 --seconds 10 --max-iters 24 --ext-backends isa,jit` → `RESULT=PASS`、`ext_backend_checks=6`、`ext_backend_ops=3`。
  - **新增扩展测试**：`tests/test_gpu_multivendor.cpp`（离线选择器/注册表；默认 20 checks，链接 `tests/stub_gpu_backends.cpp` 且四宏全开 32 checks，均 0 fail）、`tests/test_ext_isa_jit.cpp`（`EXT_ISA_JIT_OK checks=952 fail=0`，g++ 16.2.0 与 Zig 0.17.1）、`tests/test_opencl_backend.cpp`（云主机 PoCL CPU：`OPENCL_BACKEND_OK checks=20 fail=0 fallback=7`；本机仅编译）、`benchmarks/bench_ext_isa_jit.cpp`。构建命令见 [extensions/README.md](../extensions/README.md)。
  - 编译运行：纯 CPU 推荐 `g++ -O2 -std=c++11 -DMYRIAD_DISABLE_PAR=1 -I . tests/test_24h.cpp -o test_24h`，然后 `./test_24h --hours 24`（或冒烟 `./test_24h --seconds 2`）。环境变量 `MYRIAD_24H_HOURS/MINUTES/SECONDS`、`MYRIAD_24H_SEED`、`MYRIAD_24H_PROGRESS_SEC`、`MYRIAD_24H_MAX_ITERS`、`MYRIAD_24H_BOUNDARY_RATIO`、`MYRIAD_24H_THRESHOLD_RATIO`、`MYRIAD_24H_CUDA`、`MYRIAD_24H_PARALLEL`、`MYRIAD_24H_BACKENDS`、`MYRIAD_24H_EXT_BACKENDS`。可选 CUDA 构建：`g++ -O2 -std=c++11 -DMYRIAD_ENABLE_CUDA=1 -I . tests/test_24h.cpp <myriad_cuda 目标/库> -o test_24h --cuda`（需本地 CUDA 工具链；**只应在用户明确指示且机器空闲时手动运行，日常/默认 24H 测试不自动跑 CUDA**；本机当前未实际运行 CUDA 或并行扩展测试，仅做条件编译路径 `-fsyntax-only` 检查）。2026-12-29 单进程 CPU smoke：`--seconds 2 --progress-sec 1` 输出 `RESULT=PASS`、checks=29680、fail=0、iterations=2130、elapsed_s=2.003、`boundary_ratio=0.350235`、`threshold_ratio=0.150235`（日志 `tests/logs/test_24h_smoke_20261229_extensions.log`）；未做 24h 实跑。
- `benchmarks/eval_ours_300.cpp`（脚本 `scripts/run_baseline_300.ps1`）：≥300 样本我方基线评测器（GMP 仅用于校验）。脚本编译依赖环境变量 `GMP_PREFIX`（含 `include` 与 `lib/libgmp.a`），编译器默认为 PATH 上的 `g++`（可用 `-Gxx` 指定；不要用 zig，`zig -O2` 会把哨兵计时循环优化掉）。300 轮实测结果：冻结规则下每项接受样本 0（详见 `docs/BENCHMARKS.md` 第 10 节）。

完整数据与口径见 [BENCHMARKS.md](BENCHMARKS.md)。

## BigFloat 除法 guard 位回归（2026-12-30）

- 新增 `tests/test_bigfloat_div_guard.cpp`：随机 <=p 位操作数、短除数/精确半数舍入、超精度回退、零值、`q*B-k` 边界公开 `div()` 与 `divVecApproxRaw()` 对拍。
- 编译运行：`g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I . tests/test_bigfloat_div_guard.cpp -o test_bigfloat_div_guard.exe`；新头 `checks=2539 fails=0`，旧头（备份 `myriad.h.bak-20261230-0349`）`checks=2594 fails=111`（小 guard 时近似商大 1，公开 `div` 亦受影响）。
- 其它回归（新头）：`test_bigfloat_review`（GMP）`checks=1724 fails=0`；`test_bigtypes` `checks=95 fails=0`；`test_basic` 15/15；`verify_radix` 840/0；`random_gmp_test` 14328/0；单头 `build_single_header.py --check` 通过。
