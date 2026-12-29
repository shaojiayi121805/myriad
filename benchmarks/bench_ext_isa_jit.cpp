// Lightweight ext-backend benchmark: host myriad primitives vs GJ-ISA interpreter
// vs GJ-JIT template kernels. Single process, short wall time, 3 rounds (median + min).
//
// Build: g++ -O2 -std=c++11 -I . benchmarks/bench_ext_isa_jit.cpp -o bench_ext_isa_jit.exe
// Rows: EXT_BENCH|op=...|impl=...|n=...|us=...|median_us=...|min_us=...|note=...
// Unavailable paths emit SKIP. This is a smoke-level comparison; numbers are
// wall-clock on this host and include VM/dispatch overhead for the interpreter
// and JIT rows (raw primitive rows use preallocated buffers).
#include "../extensions/isa_jit/isa/gj_isa.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <random>
#include <string>
#include <vector>

using gjisa::u64;
using gjisa::Module;
using gjisa::VM;
using gjjit::Engine;
using gjjit::JitPolicy;

static std::mt19937_64 rng(0x243F6A8885A308D3ULL);

static std::vector<u64> randVec(int n) {
    std::vector<u64> v((size_t)n);
    for (int i = 0; i < n; i++) v[(size_t)i] = rng();
    return v;
}

static double median(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}
static double vmin(const std::vector<double> &v) {
    return *std::min_element(v.begin(), v.end());
}

typedef std::chrono::high_resolution_clock clk_t;

template <class F>
static double timeOp(F fn, int rep) {
    clk_t::time_point t0 = clk_t::now();
    for (int i = 0; i < rep; i++) fn(i);
    clk_t::time_point t1 = clk_t::now();
    double ns = std::chrono::duration<double, std::nano>(t1 - t0).count();
    return ns / (double)rep;
}

static void row(const std::string &op, const std::string &impl, int n,
                const std::vector<double> &samples, const std::string &note) {
    double med = median(samples), mn = vmin(samples);
    std::printf("EXT_BENCH|op=%s|impl=%s|n=%d|us=%.4f|median_us=%.4f|min_us=%.4f|note=%s\n",
                op.c_str(), impl.c_str(), n, med / 1000.0, med / 1000.0, mn / 1000.0, note.c_str());
}

template <class F>
static void measure(const std::string &op, const std::string &impl, int n, F fn,
                    int rep, bool avail, const std::string &note) {
    if (!avail) {
        std::printf("EXT_BENCH|op=%s|impl=%s|n=%d|us=-1|status=SKIP|note=%s\n",
                    op.c_str(), impl.c_str(), n, note.c_str());
        return;
    }
    fn(0);  // warmup, not counted
    std::vector<double> samples;
    for (int r = 0; r < 3; r++) samples.push_back(timeOp(fn, rep));
    row(op, impl, n, samples, note);
}

static const char *kNoteRaw = "raw preallocated buffers";
static const char *kNoteVm = "VM dispatch + result vector";

static void benchMulFamily(bool square) {
    int sizes[] = {8, 16, 32, 64, 128};
    const char *op = square ? "sqr" : "mul";
    Module mod = gjisa::assemble("jschool m0, m1, m2\nhalt\n");
    Engine eng;
    bool jitOk = Engine::supported();

    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
        int n = sizes[i];
        std::vector<u64> a = randVec(n), b = square ? a : randVec(n);
        int rep = n <= 8 ? 20000 : n <= 16 ? 10000 : n <= 32 ? 4000 : n <= 64 ? 1500 : 400;

        // host raw basecase
        {
            std::vector<u64> r(2 * n, 0);
            measure(op, "myriad_basecase", n, [&](int) {
                myriad::myriad_mul_basecase(r.data(), a.data(), n, b.data(), n);
            }, rep, true, kNoteRaw);
        }
        // ISA interpreter
        measure(op, "isa_interp", n, [&](int) {
            VM vm; vm.mod = &mod; vm.m[1] = a; vm.m[2] = b; vm.jit.setPolicy(JitPolicy::Off); vm.run();
        }, rep, true, kNoteVm);

        // JIT template (VM, Auto)
        if (jitOk) {
            measure(op, "jit_vm", n, [&](int) {
                VM vm; vm.mod = &mod; vm.m[1] = a; vm.m[2] = b; vm.jit.setPolicy(JitPolicy::Auto); vm.run();
            }, rep, true, kNoteVm);
            std::vector<u64> out;
            measure(op, "jit_engine", n, [&](int) {
                bool used = eng.executeMul(a, b, out);
                if (!used) out.clear();
            }, rep, true, "engine direct call");
        } else {
            std::printf("EXT_BENCH|op=%s|impl=jit_vm|n=%d|us=-1|status=SKIP|note=JIT unsupported on host\n", op, n);
            std::printf("EXT_BENCH|op=%s|impl=jit_engine|n=%d|us=-1|status=SKIP|note=JIT unsupported on host\n", op, n);
        }
    }
}

static void benchAddSub(bool isAdd) {
    const int n = 1000;
    const char *op = isAdd ? "add" : "sub";
    std::vector<u64> a = randVec(n), b = randVec(n);
    int rep = 200;
    Module modAdd = gjisa::assemble("jaddc m0, m1, m2\nhalt\n");
    Module modSub = gjisa::assemble("jsubc m0, m1, m2\nhalt\n");
    const Module &mod = isAdd ? modAdd : modSub;
    Engine eng;
    bool jitOk = Engine::supported();

    {
        std::vector<u64> r(n, 0);
        measure(op, "myriad_raw", n, [&](int) {
            if (isAdd) myriad::myriad_add_n(r.data(), a.data(), b.data(), n);
            else myriad::myriad_sub_n(r.data(), a.data(), b.data(), n);
        }, rep, true, kNoteRaw);
    }
    measure(op, "isa_interp", n, [&](int) {
        VM vm; vm.mod = &mod; vm.m[1] = a; vm.m[2] = b; vm.jit.setPolicy(JitPolicy::Off); vm.run();
    }, rep, true, kNoteVm);

    if (jitOk) {
        measure(op, "jit_vm", n, [&](int) {
            VM vm; vm.mod = &mod; vm.m[1] = a; vm.m[2] = b; vm.jit.setPolicy(JitPolicy::Auto); vm.run();
        }, rep, true, kNoteVm);
        std::vector<u64> out; bool cout = false;
        measure(op, "jit_engine", n, [&](int) {
            bool used = isAdd ? eng.executeAddc(a, b, false, out, cout)
                              : eng.executeSubc(a, b, false, out, cout);
            if (!used) out.clear();
        }, rep, true, "engine direct call");
    } else {
        std::printf("EXT_BENCH|op=%s|impl=jit_vm|n=%d|us=-1|status=SKIP|note=JIT unsupported on host\n", op, n);
        std::printf("EXT_BENCH|op=%s|impl=jit_engine|n=%d|us=-1|status=SKIP|note=JIT unsupported on host\n", op, n);
    }
}

static void benchNtt() {
    const u64 p = 998244353ULL;
    const int rep = 20000;
    Engine eng;
    bool jitOk = Engine::supported();
    Module mod = gjisa::assemble("ldi s15, " + std::to_string(p) + "\njntt m0, m1, m2\nhalt\n");

    for (int i = 0; i < 4; i++) {
        u64 u = rng() % p, v = rng() % p, w = rng() % p;
        std::vector<u64> U(1, u), V(1, v), W(1, w);

        measure("ntt", "scalar", 1, [&](int) {
            u64 up = (u + v) % p;
            u64 d = (u >= v) ? u - v : p + u - v;
            u64 vp = (w * d) % p;
            (void)up; (void)vp;
        }, rep, true, "scalar mod arithmetic");

        measure("ntt", "isa_interp", 1, [&](int) {
            VM vm; vm.mod = &mod; vm.m[0] = U; vm.m[1] = V; vm.m[2] = W; vm.jit.setPolicy(JitPolicy::Off); vm.run();
        }, rep, true, kNoteVm);

        if (jitOk) {
            measure("ntt", "jit_vm", 1, [&](int) {
                VM vm; vm.mod = &mod; vm.m[0] = U; vm.m[1] = V; vm.m[2] = W; vm.jit.setPolicy(JitPolicy::Auto); vm.run();
            }, rep, true, kNoteVm);
            u64 nu = 0, nv = 0;
            measure("ntt", "jit_engine", 1, [&](int) {
                bool used = eng.executeNtt(u, v, w, p, nu, nv);
                if (!used) { nu = 0; nv = 0; }
            }, rep, true, "engine direct call");
        } else {
            std::printf("EXT_BENCH|op=ntt|impl=jit_vm|n=1|us=-1|status=SKIP|note=JIT unsupported on host\n");
            std::printf("EXT_BENCH|op=ntt|impl=jit_engine|n=1|us=-1|status=SKIP|note=JIT unsupported on host\n");
        }
    }
}

int main() {
    std::printf("# EXT_BENCH host=%s jit_supported=%d\n", Engine::archName(), Engine::supported() ? 1 : 0);
    benchMulFamily(false);
    benchMulFamily(true);
    benchAddSub(true);
    benchAddSub(false);
    benchNtt();
    std::printf("# EXT_BENCH done\n");
    return 0;
}
