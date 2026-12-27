# 测试说明

本仓库的测试分为三类：

1. **不依赖 GMP 的基础测试**：`tests/test_basic.cpp`、`tests/test_bigtypes.cpp`、`tests/verify_big.cpp`、`tests/verify_fft.cpp`、`tests/verify_radix.cpp`，以及运行期分派/自适应冒烟 `tests/test_dispatch.cpp`、离线 GPU 选择器 `tests/gpu_selector_test.cpp`（两者均不依赖 CUDA 与 GMP，可在无 GPU 的 CI 中运行）。
2. **需要 GMP 的对拍测试**：`tests/random_gmp_test.cpp`、`tests/verify_small.cpp`（依赖 GMP 参考值，并使用 `benchmarks/gmp_c_hotpath.h`），以及部分基准程序。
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

# 运行期分派/自适应冒烟（不依赖 GMP）
g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I . tests/test_dispatch.cpp -o test_dispatch
for be in auto scalar sse2 avx1 avx2 avx512; do
    MYRIAD_FORCE_BACKEND=$be MYRIAD_THREADS=1 MYRIAD_MAX_THREADS=4 ./test_dispatch
done

# 离线 GPU 选择器测试（不依赖 CUDA/GMP，可在任意平台运行）
g++ -O2 -std=c++11 -I . tests/gpu_selector_test.cpp -o gpu_selector_test
./gpu_selector_test

# 需要 GMP（把 $GMP_PREFIX 换成本机 GMP 安装前缀）
g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I . \
    -I "$GMP_PREFIX/include" tests/random_gmp_test.cpp "$GMP_PREFIX/lib/libgmp.a" -o random_gmp_test
./random_gmp_test

g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I . \
    -I "$GMP_PREFIX/include" tests/verify_small.cpp "$GMP_PREFIX/lib/libgmp.a" -o verify_small
./verify_small

```

## 本次发布实际验证结果

环境：Windows x64 + MinGW-w64 g++ 16.2.0，GMP 6.2.1；日志在 `tests/logs/`（统一头运行日志以 `unified_` 为前缀）。

| 测试 | 结果 |
|---|---|
| `test_basic` | `all basic checks passed (15 checks)` |
| `test_bigtypes` | `checks=95 fails=0` |
| `test_dispatch` | 后端矩阵（`auto/scalar/sse2/avx1/avx2/avx512`）+ 阈值覆盖 + 单线程自适应：全部通过（`tests/logs/adaptive_dispatch_local_20261227.log`） |
| `gpu_selector_test` | `checks=15 fail=0`（离线选择器，`MYRIAD_ENABLE_CUDA=0`，`tests/logs/gpu_selector_local_20261227.log`） |
| `random_gmp_test` | `checks=14328 fails=0` |
| `verify_small` | `VERIFY_SMALL_TOTAL total=12 fail=0` |
| `verify_big` | `VERIFY_BIG total=68 fail=0` |
| `verify_fft` | `VERIFY_FFT_TOTAL total=78 fail=0` |
| `verify_radix` | `VERIFY_RADIX total=840 fail=0` |
| `gpu_stress`（需本机 CUDA） | 本机留存 11 轮 × 1921 对拍 = 21,131 对拍 `fail=0`（`benchmarks/results/gpu_stress_20261227.log`）；历史 2 次间歇不一致已在 legacy 回退路径同签名复现并定位为旋转因子表重建竞态，修复后复测 `fail=0` |
| `gpu_transition_test`（需本机 CUDA） | legacy 回退路径 500 轮 / 1000 对拍 `fail=0`；默认 fast 路径 500 轮 / 1000 对拍 `fail=0`（`tests/logs/gpu_transition_local_20261227.log`） |

额外构建冒烟：

- 默认并行构建（不加 `-DMYRIAD_DISABLE_PAR=1`）运行 `test_basic`：通过（15 checks）；`MYRIAD_THREADS=1` 下同样通过。
- `-DGJ_DISABLE_WIN_ASM=1` 运行 `test_basic`：通过（15 checks）。
- `tests/test_dispatch.cpp` 运行期后端/阈值/单线程自适应矩阵（`MYRIAD_FORCE_BACKEND=auto/scalar/sse2/avx1/avx2/avx512`，配合 `MYRIAD_NTT_THRESH=4096`、`MYRIAD_SSE2_MIN=48`、`MYRIAD_CUDA_MIN_LIMBS=8192`、`MYRIAD_THREADS=1`、`MYRIAD_MAX_THREADS=4`）：全部通过；本机 i5-12600KF 无 AVX-512，强制 `avx512` 按设计回退到 `avx2`。
- 早期实验性十进制内核已从主分支移除；原来的 `-DGJ_DECIMAL_KERNEL=1` 编译失败记录不再适用当前源码。

### CI（GitHub Actions，`.github/workflows/ci.yml`）

- 作业（主工作流 `ci.yml`）：Linux GCC（全量测试 + 强制后端/阈值覆盖矩阵 + 单线程自适应 + 单头一致性校验）、Linux Clang、ASan+UBSan、Windows MinGW（MSYS2）、ARM64（`ubuntu-24.04-arm`，`continue-on-error` 的非阻断编译/标量路径冒烟）。
- macOS 作业单独位于 `.github/workflows/macos-ci.yml`（`macos-15-intel`）：**离开主 CI 不代表通过**。GitHub 托管 macOS runner 自 2026-11 起容量紧张，本仓库此前 6 次尝试（run `52104668480`/`52108896748`/`52113276962` 用 `macos-latest`，`52115200491`/`52119854429` 用 `macos-15-intel` 含 1 次 rerun，`52127095514` 试验 `continue-on-error`）全部在排队 15 分钟后被取消（`runner_id=0`、`steps=[]`，annotation："The job was not acquired by Runner of type hosted even after multiple attempts"）。实测 `continue-on-error` 对被取消的作业无效（该 run 结论仍为 failure），故拆为独立工作流：runner 可用时照常产出真实 macOS 结果；未获得 runner 时该工作流显示 cancelled，**macOS 属“未验证”**，待托管 runner 可用或接入自托管 macOS runner 后重跑。
- 单头校验：`python3 scripts/build_single_header.py --check`。
- 强制后端矩阵（`MYRIAD_FORCE_BACKEND=auto|scalar|sse2|avx1|avx2|avx512`）验证的是**运行期分派与回退逻辑**，不等于在对应 ISA 硬件上的性能实测。
- 运行记录（如实）：run `52104668480`（`8fcb838`）、`52108896748`（`295f99e`）、`52113276962`（`1d10b44`）、`52115200491`（`1eb1b4e`）、`52119854429`（`25887f8`）中，Linux GCC、Linux Clang、ASan+UBSan、Windows MinGW、Linux ARM64 五个作业均成功，macOS 均 cancelled（见上）。拆分为独立工作流后：主工作流 `CI` run `52129147657`（`1980927`）5 个作业全部 success；独立 `macOS CI (best-effort)` run `52129147666` 仍 cancelled（排队 15 分钟未获 runner）——**macOS 仍属未验证**。最新状态以仓库 Actions 页为准。

## 编译警告说明

g++ 16.2.0 在 `-O2` 下会对头文件内 `powModWithCtxTo` 的一段 `memcpy` 给出 `-Wstringop-overread` 警告（`tab[32*32]` 的静态分析误报/边界提示）。本次测试在存在该警告的情况下编译并运行通过；尚未消除该警告，详见 `tests/logs/unified_test_basic.build.log`。

## 基准程序

- `benchmarks/bench_final.cpp`：目标负载 4 轮交替基准（本库 vs GMP）；串行构建加 `-DMYRIAD_DISABLE_PAR=1`，线程池构建省略该宏。需要 GMP 与 `benchmarks/gmp_c_hotpath.h`。
- `benchmarks/bench_gmp_base.cpp`：GMP 基线采样程序。
- `benchmarks/bench_highlevel_gmp.cpp`：高层类型 (BigRat/BigFloat) 与 GMP 的对比基准。
- `benchmarks/gpu_bench.cpp`：GPU 单次延迟与批量吞吐基准；需要 `myriad_cuda.cu` 编译出的动态库及 GMP。
- `tools/calibrate_thresholds.cpp`（脚本 `scripts/run_calibrate.ps1`）：独立阈值标定程序，输出人读表 / `--csv` / `--emit-header`；本机结果见 `benchmarks/results/thresholds_calibration_20261227.log` / `.csv`。

完整数据与口径见 [BENCHMARKS.md](BENCHMARKS.md)。
