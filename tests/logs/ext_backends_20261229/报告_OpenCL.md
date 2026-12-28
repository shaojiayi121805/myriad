# OpenCL 通用（vendor-neutral）后端移植报告（myriad_opencl）

日期：2026-12-29
工作树：`D:\dsh-data\项目\大数库内核与通用化\回复\GitHub发布_20261227\worktrees\ext-backends`（分支 agent/ext-backends，基于 main 3123d2c）

**结论先行：** 已实现可选的 vendor-neutral 通用 OpenCL 后端（AMD / Intel / NVIDIA / 其它 OpenCL 设备）。Windows 本机仅做编译检查（未在本机 RTX 5060 上执行任何 OpenCL kernel）；云主机 PoCL CPU OpenCL 环境完成逐位对拍，20 项 NTT 乘法/平方/批量用例全部通过（**逻辑验证**）。**真实 GPU 未实跑，`verified=0`，选择器默认回退 CPU**；PoCL 为 CPU 模拟，其结果不计入任何 GPU 性能结论。

---

## 1. 文件清单

交付（仅允许写入的路径）：

| 文件 | 大小 / 行数 | SHA-256（Windows 与 VM 克隆一致） | 说明 |
|---|---:|---|---|
| `extensions/opencl/myriad_opencl.cpp` | 30 623 B，771 行 | `74B06A461D0172D241DD53A498E7C6A0423F52B6E244ECCB3977532595BECA71` | 自包含 C++11、纯 ASCII 的 OpenCL 后端；运行时动态加载 ICD，内嵌 OpenCL C 内核，3 素数 NTT + Garner CRT；实现共享扩展 C ABI 六个函数。 |
| `tests/test_opencl_backend.cpp` | 9 816 B，276 行 | `8E2A94BC94C3927183AB10E9D5A013131143BFFCD28867D4499ED476A8774507` | 不依赖 GMP 的对拍测试：链接 `myriad.h` 的 `BigInt` 做逐 limb 比较；含 `--probe` 只打印 caps。 |
| `extensions/common/myriad_gpu_backend.h` | （既有共享 ABI 头，未改动） | `3CAEC672BCA3256B08F92D3840521E482DC7BD063D1ED36F8E3FCD51C953D2C0` | C ABI 结构与枚举定义；后端按其布局填值。 |

日志（`回复\扩展后端补齐_20261229\logs\opencl\`）：

| 文件 | 内容 |
|---|---|
| `pocl_run.log` | 云主机 PoCL 编译 + 实跑 + probe 完整输出（`OPENCL_BACKEND_OK checks=20 fail=0 fallback=7`）。 |
| `pocl_probe.log` | 云主机 PoCL CPU 设备 caps 探测输出。 |
| `win_probe.out.txt` | Windows 本机仅探测（不 enqueue kernel）的 `Gpu::Backends()` / `SelectPlan` 输出。 |
| `win_probe.err.txt` | 本机探测 stderr（空）。 |

未改动：`src/`、`myriad.h`、`scripts/`、`docs/`、`README.md`、`tests/test_24h.cpp` 及其它既有文件；未执行 git commit/push；未触碰其它 worktree。VM 克隆内仅新增上述两个交付源文件 + 共享头，`git status` 未触及任何跟踪文件。

---

## 2. 与 `myriad_cuda.cu` 对照

### 2.1 数学常量与算法（沿用 CUDA 参考，未改算法）

| 项 | myriad_cuda.cu | myriad_opencl.cpp | 备注 |
|---|---|---|---|
| 素数 | P1=998244353, P2=1004535809, P3=469762049，原根 3 | 同 | 常量未变 |
| 最大 NTT | 2^21（MAX_NTT_LOG=21） | 同（`MAX_NTT_LOG=21`） | 超过 2^21 的变换不支持（设计如此） |
| Garner CRT 常量 | BC_INV12=669690699, BC_INV123=354521948, BC_P12=1002772198720536577 | 同 | 未变 |
| limb 拆分 | 每 64 位 limb 拆 2×32 位做卷积 | 同 | 主机端重组 32 位进位链 |
| 卷积位置 | 设备端 NTT，主机端 Garner CRT + 进位链 | 同 | 见 2.2 |
| 小尺寸 | — | 内部 `MIN_LIMBS=16`，不足 16 limb 返回 `-10` 回退 CPU | 与测试预期一致 |

### 2.2 结构差异（OpenCL 为最小可用路径，未搬融合快路径）

| 项 | myriad_cuda.cu | myriad_opencl.cpp |
|---|---|---|
| 融合快路径 | 持久 grid + warp shuffle + 共享内存前缀扫描 CRT 的融合 kernel | **未实现**；仅保留 NTT 回退级路径 |
| 设备内核 | 12 个 `__global__`（含融合/CRT 前缀） | 4 个 OpenCL C 内核：`k_bitrev`、`k_stage`、`k_point`、`k_scale` |
| CRT | 块前缀扫描三段 kernel + 主机 Garner | 主机端 Garner CRT + 32 位进位链 |
| 编译期依赖 | CUDA toolkit | **不依赖任何 OpenCL 头**：最小 CL 类型/枚举/函数指针在文件内自备，ICD 运行时加载 |
| 设备中立 | 仅 NVIDIA | 平台/设备名映射：NVIDIA→1，AMD/Radeon→6，Intel→3，其它→5（OTHER） |
| 上下文/缓冲 | CUDA 流/对象池 | 单 context + command queue + 临时缓冲，结果内部缓存；入口互斥保护 |

### 2.3 C ABI 对照（与 `src/87_gpu_multivendor.h` extern "C" 声明逐字一致）

| 87 头声明 | myriad_opencl.cpp 实现 |
|---|---|
| `int myriad_opencl_caps(MyriadGpuCapsC *out)` | 已实现 |
| `int myriad_opencl_set_enabled(int on)` | 已实现 |
| `int myriad_opencl_enabled(void)` | 已实现 |
| `int myriad_opencl_mul(const uint64_t*, int, const uint64_t*, int, uint64_t*, int*, int)` | 已实现 |
| `int myriad_opencl_batch_mul(const uint64_t*, const int*, const uint64_t*, const int*, int, int, int, int, int, uint64_t*, int, int*)` | 已实现（逐项循环调 `mul`，单项失败写 `outLens[i]=-1`） |
| `void myriad_opencl_release(void)` | 已实现（释放缓存对象并 `dlclose` ICD） |

### 2.4 `caps` 填值

| 字段 | 值 | 说明 |
|---|---:|---|
| `abiVersion` | 1 | `MYRIAD_GPU_ABI_VERSION` |
| `api` | 2 | `MYRIAD_GPU_API_OPENCL` |
| `vendor` | 按平台/设备名映射 | 探测失败记 5（OTHER） |
| `computeUnits` / `smCount` | `CL_DEVICE_MAX_COMPUTE_UNITS` | 探测失败为 0；PoCL CPU 设备值见第 6 节 |
| `maxThreadsPerSM` | 0 | 无对应 OpenCL 查询，记 0（未知） |
| `maxWorkgroupSize` | `CL_DEVICE_MAX_WORK_GROUP_SIZE` | 探测失败为 0 |
| `totalGlobalMemMB` | `CL_DEVICE_GLOBAL_MEM_SIZE` / 1 MiB | 探测失败为 0 |
| `maxNttLog` | 21 | 与算法上限一致 |
| `fastPathOk` | 探测可用则 1，否则 0 | 本后端未实现融合快路径，该字段仅表示 NTT 级路径可跑 |
| `usable` | 探测成功且可用为 1，否则 0 | 不可用时 `caps` 返回负值 |
| `verified` | **0（恒为 0）** | 未在真实硬件验证，永不在此构建置 1 |
| `name` / `note` | 英文 | note 形如 `OpenCL backend; device: GPU|CPU; verified=0 (not verified on real GPU)` |

---

## 3. 实现要点

1. **动态加载 ICD，编译期无 OpenCL 依赖**：Windows `LoadLibraryA("OpenCL.dll")` + `GetProcAddress`；Linux `dlopen("libOpenCL.so.1")`（回退 `libOpenCL.so`）+ `dlsym`。类型/枚举/PFN 全部在文件内声明，纯 C++11、纯 ASCII。
2. **内嵌 OpenCL C 源码**：内核字符串在运行时 `clCreateProgramWithSource` + `clBuildProgram`；构建失败时读取 build log 写入 caps note 便于诊断。program/kernel/队列/临时缓冲内部缓存，`g_mtx` 互斥，入口线程安全。
3. **设备选择**：优先 `CL_DEVICE_TYPE_GPU`；找不到 GPU 时退而选 `CL_DEVICE_TYPE_CPU`（供 PoCL 等 CPU 模拟做逻辑验证），note 标注实际设备类型。
4. **NTT 流程**：每素数段独立位逆序 → 逐级蝶形（`k_stage`）→ 逐点乘（`k_point`）→ 逆 NTT → 乘逆 N；主机端三素数 Garner 重组并做 32 位进位链。
5. **输入校验与错误码**：空指针或 `la<=0`/`lb<=0`（含 0 limb 操作数）返回 `-2`；不足 16 limb 返回 `-10`；所需 NTT 超过 2^21 返回 `-20`；初始化/缓冲/写读/内核错误分别返回 `-1/-4/-7/-5` 等。0 limb 或空操作数不进入设备路径，直接回退 CPU。
6. **回退约定**：`mul`/`batch_mul` 任何失败、超时、内核构建错误、尺寸过小一律返回负值，由调用方回退 CPU（或下一后端）；批量路径单项失败经 `outLens[i] == -1` 上报。

---

## 4. 检查命令与真实输出

### 4.1 Windows 本机（仅编译检查；未执行任何 OpenCL 计算）

- 工具链：g++ (MinGW-W64 x86_64-ucrt-posix-seh, Brecht Sanders) **16.2.0**，PATH。
- 测试程序编译（动态加载 ICD，**不链接** `-lOpenCL`）：

```
g++ -O2 -std=c++11 -I <worktree> ^
  <worktree>\tests\test_opencl_backend.cpp ^
  <worktree>\extensions\opencl\myriad_opencl.cpp ^
  -o C:\dsh-work\ext-opencl\test_opencl.exe
```

退出码 **0**，0 error（产物 `test_opencl.exe` **未运行**，本机 RTX 5060 未执行 kernel）。

- 仅探测程序（`-DMYRIAD_ENABLE_OPENCL=1`，只调 `caps` 与 `SelectPlan`，不 enqueue kernel）输出（`win_probe.out.txt`）：

```
backend 0: api=0 vendor=0 usable=0 verified=0 fastPathOk=0 name=""
  note="CUDA backend not compiled (MYRIAD_ENABLE_CUDA=0)"
  plan: useGpu=0 reason="backend/device unavailable"
backend 1: api=2 vendor=1 usable=1 verified=0 fastPathOk=1 name="NVIDIA GeForce RTX 5060"
  note="OpenCL backend; device: GPU; verified=0 (not verified on real GPU)"
  plan: useGpu=0 reason="backend not hardware-verified (set MYRIAD_GPU_ALLOW_UNVERIFIED=1 to opt in)"
```

即：本机探测到 RTX 5060，`usable=1` 但 `verified=0`；选择器默认 `useGpu=0` 回退 CPU，须显式 `MYRIAD_GPU_ALLOW_UNVERIFIED=1` 才放开。

### 4.2 云主机 PoCL 逻辑验证（关键证据）

环境：Ubuntu 22.04.5 LTS，g++ **11.4.0**，2 vCPU；`pocl-opencl-icd 1.8-3`（`libpocl.so.2.8.0`），ICD 设备 `pthread-Intel(R) Xeon(R) Platinum 8457C`（**CPU 模拟设备**）。

编译与实跑（`taskset -c 0` 单进程短时运行；PoCL JIT 编译内核）：

```
g++ -O2 -std=c++11 -I repo repo/tests/test_opencl_backend.cpp ^
  repo/extensions/opencl/myriad_opencl.cpp -ldl -lpthread -o test
taskset -c 0 ./test
```

输出（`pocl_run.log`）：

```
=== build ===
=== run taskset -c 0 ===
OPENCL_BACKEND_OK checks=20 fail=0 fallback=7
=== exit=0 ===
=== probe ===
opencl caps: status=0 usable=1 verified=0 api=2 vendor=3
  name="pthread-Intel(R) Xeon(R) Platinum 8457C" note="OpenCL backend; device: CPU; verified=0 (not verified on real GPU)"
  computeUnits=3681841 maxWorkgroup=0 memMB=0 maxNttLog=21 fastPathOk=1
```

**20 项 NTT 路径对拍**（与 `myriad::BigInt` 参考逐 limb 比较，全部一致）：

- 等长随机乘法：16 / 17 / 32 / 64 / 128 / 256 / 512 limb；
- 不等长：32×48、64×17、100×100；
- 约 2048 limb 三组：2048×2048、2048×1999、2048×2048；
- 平方（square 标志）：32、128、2048；
- 批量 4 项不等长：`[16,32,17,64] × [20,16,32,17]`。

另有 7 项小尺寸用例（1/2/3/5/8 limb、3×5、全 1 进位链 4 limb）按预期返回负值回退 CPU（`fallback=7`），不计入 NTT 对拍。

> **性能口径：** PoCL 是 CPU 上的 OpenCL 模拟实现，其运行结果**仅用于数学/逻辑正确性验证**，不代表任何真实 GPU 的吞吐、延迟或占用率；本报告不提供、也不据此外推任何 GPU 性能数字。

---

## 5. 开发过程中修复的问题（留痕）

1. **`k_stage` 线程映射越界写**：初版线程块下标计算使上半线程写入不存在的第二块，越界覆盖缓冲区外元数据（Valgrind 报 `Invalid write of size 4`），表现为 glibc 堆损坏 / PoCL JIT 线程 abort。已改为 `blk=i/len; j=i%len; 守卫 j<halfLen`，与 CUDA `k_stage` 语义一致；复核无越界写。
2. **逆 NTT 缺位逆序**：正向 NTT 装载时做位逆序，逆变换需对输入再做一次位逆序（该置换自逆）。初版逆 NTT 跳过位逆序，导致除 DC 系数外卷积残差错误。已在逆 NTT 前补 `k_bitrev`，单测正向/逆向往返恢复原向量后再跑全量对拍。

---

## 6. 已知设备信息异常（PoCL CPU 设备上报值，非我方误读）

在 PoCL pthread 设备上用独立小程序（真实 OpenCL 头）复核 `clGetDeviceInfo` 返回码：

- `CL_DEVICE_MAX_COMPUTE_UNITS`：rc=0，PoCL 自报 `3681841`（明显是 PoCL CPU 设备的脏值）；
- `CL_DEVICE_MAX_WORK_GROUP_SIZE`：rc=-30（`CL_INVALID_VALUE`），后端留 0；
- `CL_DEVICE_GLOBAL_MEM_SIZE`：rc=0，PoCL 自报 512 KiB，折算 `memMB=0`。

这些是 **PoCL CPU 模拟设备**上报的值，查询调用与枚举常量经复核无误；真实 GPU 上的计算单元数、最大工作组、显存均**未测量**，不得据上表推断。

---

## 7. 未验证项（不得视为已成立）

- **A. 真实 GPU kernel 未执行**：正确性仅在 PoCL CPU JIT 上验证；AMD / Intel / NVIDIA / 其它厂商真实 OpenCL GPU 上的内核编译与数值正确性均未跑过。
- **B. 真实设备能力未测**：计算单元数、最大工作组规模、显存、本地内存、子组/wave 宽度等未在真实 GPU 查询。
- **C. 融合快路径未实现**：未搬 CUDA 的持久 grid、shuffle 蝶形、共享内存前缀扫描 CRT；当前仅 NTT 级路径 + 主机 CRT，大整数乘法的设备侧并行度有限。
- **D. 并发与流未测**：入口虽有互斥保护，但真实设备上的多流并发、异步提交、缓冲复用与竞态均未验证。
- **E. 超大 NTT**：`maxNttLog=21`，超过 2^21 的变换按设计不支持。
- **F. 性能**：无真实 GPU 基准数据；任何吞吐/延迟结论须待真机实测后补充。

## 8. 回退与默认态标注

- **编译期**：`MYRIAD_ENABLE_OPENCL` 在 `src/86_gpu_adaptive.h` 默认 **0**；不定义该宏时本后端不进入二进制，也不链接 `myriad_opencl.cpp`。
- **运行期**：`caps` 返回 `verified=0`。按 `Gpu::SelectPlan`，未验证后端默认不被选择，回退 CPU；仅当环境变量 `MYRIAD_GPU_ALLOW_UNVERIFIED=1` 显式放开时才可能进入，且仍需通过 `usable` / 尺寸 / NTT 容量等检查。
- **失败回退**：任何乘法调用返回负值，调用方回退 CPU（或下一后端）；批量路径按 `outLens[i] == -1` 报告单项失败。
- **状态标注**：文件头与 caps note 均写明 `verified=0 (not verified on real GPU)`；真实 GPU 验证通过前，`verified` 不得置 1。

## 9. 后续真机复现步骤（供有真实 OpenCL GPU 的环境）

1. 定义 `-DMYRIAD_ENABLE_OPENCL=1`，链接 `extensions/opencl/myriad_opencl.cpp`，先用真机 `clBuildProgram` 编译内嵌内核，修掉设备端编译器差异。
2. 在真实 GPU 上跑 `tests/test_opencl_backend.cpp`，与 CPU/`BigInt` 参考逐 limb 对拍；重点核对不等长、平方、批量与 2048 limb 量级。
3. 复核 `computeUnits` / `maxWorkgroupSize` / 显存 / 子组宽度后，再视实测放开对应 caps 字段；`verified=1` 必须由真机验证结果支撑。
4. 如需设备侧融合快路径（shuffle/共享内存 CRT），再参照 `myriad_cuda.cu` 按目标 OpenCL 版本与子组能力移植，当前版本不包含。
