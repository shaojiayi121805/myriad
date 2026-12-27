# 测试说明

本仓库的测试分为两类：

1. **不依赖 GMP 的基础测试**：`tests/test_basic.cpp`、`tests/test_bigtypes.cpp`、`tests/verify_big.cpp`、`tests/verify_fft.cpp`、`tests/verify_radix.cpp`。
2. **需要 GMP 的对拍测试**：`tests/random_gmp_test.cpp`、`tests/verify_small.cpp`（依赖 GMP 参考值，并使用 `benchmarks/gmp_c_hotpath.h`），以及部分基准程序。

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
| `random_gmp_test` | `checks=14328 fails=0` |
| `verify_small` | `VERIFY_SMALL_TOTAL total=12 fail=0` |
| `verify_big` | `VERIFY_BIG total=68 fail=0` |
| `verify_fft` | `VERIFY_FFT_TOTAL total=78 fail=0` |
| `verify_radix` | `VERIFY_RADIX total=840 fail=0` |

额外构建冒烟：

- 默认并行构建（不加 `-DMYRIAD_DISABLE_PAR=1`）运行 `test_basic`：通过（15 checks）。
- `-DGJ_DISABLE_WIN_ASM=1` 运行 `test_basic`：通过（15 checks）。
- `tests/test_dispatch.cpp` 运行期后端/阈值/单线程自适应矩阵（`MYRIAD_FORCE_BACKEND=auto/scalar/sse2/avx1/avx2/avx512`，配合 `MYRIAD_NTT_THRESH=4096`、`MYRIAD_SSE2_MIN=48`、`MYRIAD_CUDA_MIN_LIMBS=8192`、`MYRIAD_THREADS=1`、`MYRIAD_MAX_THREADS=4`）：全部通过；本机 i5-12600KF 无 AVX-512，强制 `avx512` 按设计回退到 `avx2`。日志见 `tests/logs/adaptive_dispatch_local_20261227.log`。
- 早期实验性十进制内核已从主分支移除；原来的 `-DGJ_DECIMAL_KERNEL=1` 编译失败记录不再适用当前源码。

## 编译警告说明

g++ 16.2.0 在 `-O2` 下会对头文件内 `powModWithCtxTo` 的一段 `memcpy` 给出 `-Wstringop-overread` 警告（`tab[32*32]` 的静态分析误报/边界提示）。本次测试在存在该警告的情况下编译并运行通过；尚未消除该警告，详见 `tests/logs/unified_test_basic.build.log`。

## 基准程序

- `benchmarks/bench_final.cpp`：目标负载 4 轮交替基准（本库 vs GMP）；串行构建加 `-DMYRIAD_DISABLE_PAR=1`，线程池构建省略该宏。需要 GMP 与 `benchmarks/gmp_c_hotpath.h`。
- `benchmarks/bench_gmp_base.cpp`：GMP 基线采样程序。
- `benchmarks/bench_highlevel_gmp.cpp`：高层类型 (BigRat/BigFloat) 与 GMP 的对比基准。
- `benchmarks/gpu_bench.cpp`：GPU 单次延迟与批量吞吐基准；需要 `myriad_cuda.cu` 编译出的动态库及 GMP。

完整数据与口径见 [BENCHMARKS.md](BENCHMARKS.md)。
