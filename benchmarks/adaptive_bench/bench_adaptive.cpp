// Adaptive-routing and cross-environment benchmark for Myriad.
// Prints the probed CPU backend/profile and the route-selection decisions for
// representative sizes, then times key operations against GMP (manual ABI,
// same layout as GMP 6.2.1 x86-64) and checks results against GMP.
#include "myriad.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <ctime>
#include <string>
#include <fstream>
#include <thread>
#include <algorithm>
#include <sys/utsname.h>

extern "C" {
typedef unsigned long mp_limb_t;
typedef struct { int _mp_alloc; int _mp_size; mp_limb_t *_mp_d; } __mpz_struct;
typedef __mpz_struct mpz_t[1];
void __gmpz_init2(mpz_t, unsigned long);
void __gmpz_clear(mpz_t);
void __gmpz_mul(mpz_t, const mpz_t, const mpz_t);
void __gmpz_tdiv_qr(mpz_t, mpz_t, const mpz_t, const mpz_t);
void __gmpz_tdiv_q(mpz_t, const mpz_t, const mpz_t);
}

using namespace myriad;

static uint64_t rs = 0x243f6a8885a308d3ULL;
static inline uint64_t rnd() {
    uint64_t z = (rs += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}
static double nowSec() {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}
static void makeMyriad(BigInt &x, size_t bits) {
    size_t n = (bits + 63) / 64;
    x.d.assign(n, 0);
    for (size_t i = 0; i < n; i++) x.d[i] = rnd();
    unsigned rem = (unsigned)(bits & 63);
    if (rem) x.d[n - 1] &= ((1ULL << rem) - 1);
    x.d[n - 1] |= 1ULL << ((bits - 1) & 63);
    x.neg = false;
}
static void makeGmp(mpz_t z, const BigInt &x) {
    size_t n = x.d.size();
    for (size_t i = 0; i < n; i++) z[0]._mp_d[i] = x.d[i];
    z[0]._mp_size = (int)n;
}
static bool eqGmp(const BigInt &x, const mpz_t z) {
    if (z[0]._mp_size < 0) return false;
    size_t n = (size_t)z[0]._mp_size;
    if (x.d.size() != n) return false;
    for (size_t i = 0; i < n; i++) if (x.d[i] != z[0]._mp_d[i]) return false;
    return true;
}
template<typename F>
static double bench(F f, int reps) {
    f();
    double best = 1e30;
    for (int r = 0; r < 3; r++) {
        double t0 = nowSec();
        for (int i = 0; i < reps; i++) f();
        double dt = (nowSec() - t0) / reps;
        if (dt < best) best = dt;
    }
    return best;
}
static int repsFor(size_t bits, int base) {
    if (bits >= 10000000) return 1;
    if (bits >= 1000000) return std::min(base, 3);
    if (bits >= 262144) return std::min(base, 8);
    return base;
}
static std::string cpuModel() {
    std::ifstream f("/proc/cpuinfo");
    std::string line;
    while (std::getline(f, line)) {
        if (line.compare(0, 10, "model name") == 0) {
            size_t p = line.find(':');
            if (p != std::string::npos) {
                size_t s = line.find_first_not_of(" \t", p + 1);
                if (s != std::string::npos) return line.substr(s);
            }
        }
    }
    return "unknown";
}
static const char *yn(bool v) { return v ? "1" : "0"; }

static void printDiagnostics() {
    struct utsname u; std::memset(&u, 0, sizeof(u));
    if (uname(&u) == 0) printf("ENV sysname=%s release=%s machine=%s\n", u.sysname, u.release, u.machine);
    printf("ENV cpu_model=%s\n", cpuModel().c_str());
    printf("ENV hw_concurrency=%u\n", (unsigned)std::thread::hardware_concurrency());
    printf("ADAPT backend_requested=%s backend_active=%s\n",
           gjcpu::requestedBackend(), gjcpu::backendName());
    printf("ADAPT caps sse2=%s avx1=%s avx2=%s avx512=%s bmi2=%s adx=%s neon=%s\n",
           yn(gjcpu::hasSse2()), yn(gjcpu::hasAvx1()), yn(gjcpu::hasAvx2()),
           yn(gjcpu::hasAvx512()), yn(gjcpu::hasBmi2()), yn(gjcpu::hasAdx()),
           yn(gjcpu::hasNeon()));
    const tuning::RuntimeConfig &c = tuning::runtime();
    printf("ADAPT profile=%s arch=%s cpu_threads=%u max_threads=%d\n",
           c.profile, c.cpuArch, c.cpuThreads, c.maxThreads);
    printf("ADAPT thresholds kara=%zu sqrKara=%zu toom=%zu toomMul=%zu toom4=%zu "
           "ntt=%zu fft=%zu fftMaxN=%zu divDcMin=%zu bzBase=%zu gjBzBase=%zu "
           "parMin=%zu kparMin=%zu sse2Min=%zu avx2Min=%zu avx512Min=%zu neonMin=%zu\n",
           tuning::karaThresh(), tuning::sqrKaraThresh(), tuning::toomThresh(),
           tuning::toomMulThresh(), tuning::toom4Thresh(), tuning::nttThresh(),
           tuning::fftThresh(), tuning::fftMaxN(), tuning::divDcMin(),
           tuning::bzBase(), tuning::gjBzBase(), tuning::parMin(),
           tuning::kparMin(), tuning::sse2Min(), tuning::avx2Min(),
           tuning::avx512Min(), tuning::neonMin());
    printf("ROUTE_MATRIX limbs=size fftWins(hasAvx2&&cost) nttWins toom3 selected\n");
    size_t sizes[] = {128, 256, 512, 1024, 4096, 8192, 32768};
    for (size_t i = 0; i < sizeof(sizes)/sizeof(sizes[0]); i++) {
        size_t n = sizes[i];
        bool fft = gjcpu::hasAvx2() && gjfft::fftWins(n, n, false);
        bool ntt = gjntt::nttWins(n, n, false);
        bool toom = gjmul::toom3EqWins(n);
        const char *sel = fft ? "FFT" : (ntt ? "NTT" : (toom ? "TOOM3" : "KARA_OR_SCHOOL"));
        printf("ROUTE n=%zu fft=%d ntt=%d toom3=%d selected=%s\n",
               n, (int)fft, (int)ntt, (int)toom, sel);
    }
    printf("FLOW single_limb_div=%s div10_fast_nge64=1\n", "divmodSmall-O(n)");
}

static void benchMul(bool onlyMul) {
    (void)onlyMul;
    size_t sizes[] = {16384, 32768, 65536, 131072, 262144, 524288, 1048576};
    printf("-- mul (best of 3) --\n");
    for (size_t i = 0; i < sizeof(sizes)/sizeof(sizes[0]); i++) {
        size_t bits = sizes[i];
        BigInt a, b, c; makeMyriad(a, bits); makeMyriad(b, bits);
        a.d[0] |= 1; b.d[0] |= 1;
        mpz_t A, B, C; __gmpz_init2(A, bits + 128); __gmpz_init2(B, bits + 128); __gmpz_init2(C, bits * 2 + 256);
        makeGmp(A, a); makeGmp(B, b);
        int reps = repsFor(bits, 5);
        double tm = bench([&]{ c = mul(a, b); }, reps);
        double tg = bench([&]{ __gmpz_mul(C, A, B); }, reps);
        BigInt c0 = mul(a, b); __gmpz_mul(C, A, B);
        bool ok = eqGmp(c0, C);
        printf("mul %8zu bits ok=%d my=%9.4f ms gmp=%9.4f ms ratio=%6.2fx\n",
               bits, (int)ok, tm * 1e3, tg * 1e3, tm / tg);
        fflush(stdout);
        __gmpz_clear(A); __gmpz_clear(B); __gmpz_clear(C);
    }
}

static void benchDivAndSmall(bool onlyMul) {
    if (onlyMul) return;
    printf("-- equal-width operator/ vs GMP tdiv_q --\n");
    size_t same[] = {65536, 262144, 1048576};
    for (size_t i = 0; i < sizeof(same)/sizeof(same[0]); i++) {
        size_t bits = same[i];
        BigInt A, B; makeMyriad(A, bits); makeMyriad(B, bits);
        if (cmpAbs(A, B) < 0) std::swap(A, B);
        mpz_t GA, GB, GQ; __gmpz_init2(GA, bits + 128); __gmpz_init2(GB, bits + 128); __gmpz_init2(GQ, bits + 128);
        makeGmp(GA, A); makeGmp(GB, B);
        int reps = repsFor(bits, 5);
        double tm = bench([&]{ BigInt q = div(A, B); }, reps);
        double tg = bench([&]{ __gmpz_tdiv_q(GQ, GA, GB); }, reps);
        __gmpz_clear(GA); __gmpz_clear(GB); __gmpz_clear(GQ);
        printf("div  %8zu/%zu bits ok=n/a my=%9.4f us gmp=%9.4f us ratio=%6.2fx\n",
               bits, bits, tm * 1e6, tg * 1e6, tm / tg);
        fflush(stdout);
    }
    printf("-- giant dividend / single-limb divisor --\n");
    struct SC { unsigned long long digits; unsigned long long div; const char *tag; };
    SC cases[] = {{10000000ULL, 7ULL, "10m digits / 7"}, {10000000ULL, 10ULL, "10m digits / 10"}};
    for (size_t i = 0; i < sizeof(cases)/sizeof(cases[0]); i++) {
        SC sc = cases[i];
        size_t bits = (size_t)((long double)sc.digits * 3.32192809488736234787L) + 1;
        BigInt A; makeMyriad(A, bits); BigInt B((u64)sc.div);
        mpz_t GA, GB, GQ, GR;
        __gmpz_init2(GA, bits + 128); __gmpz_init2(GB, 128);
        __gmpz_init2(GQ, bits + 128); __gmpz_init2(GR, 128);
        makeGmp(GA, A); makeGmp(GB, B);
        BigInt q, R;
        double t0 = nowSec(); divmod(A, B, q, R); double tm = nowSec() - t0;
        t0 = nowSec(); __gmpz_tdiv_qr(GQ, GR, GA, GB); double tg = nowSec() - t0;
        bool ok = eqGmp(q, GQ) && GR[0]._mp_size <= 1 && B.d.size() == 1 &&
                  (GR[0]._mp_size == 0 ? 0 : (u64)GR[0]._mp_d[0]) == (R.d.empty() ? 0 : R.d[0]);
        printf("small %-18s limbs=%zu ok=%d my=%8.3f ms gmp=%8.3f ms ratio=%5.2fx\n",
               sc.tag, A.d.size(), (int)ok, tm * 1e3, tg * 1e3, tm / tg);
        fflush(stdout);
        __gmpz_clear(GA); __gmpz_clear(GB); __gmpz_clear(GQ); __gmpz_clear(GR);
    }
}

int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "all";
    bool diagOnly = std::strcmp(what, "diag") == 0;
    bool mulOnly = std::strcmp(what, "mul") == 0;
    printf("== Myriad adaptive/cross-environment bench (mode=%s) ==\n", what);
    printDiagnostics();
    if (diagOnly) return 0;
    benchMul(mulOnly);
    benchDivAndSmall(mulOnly);
    printf("== END mode=%s ==\n", what);
    return 0;
}
