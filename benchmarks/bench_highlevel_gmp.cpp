// bench_highlevel_gmp.cpp — 高层三接口 BigInt / BigRat / BigFloat 对拍 GMP mpz / mpq / mpf
// 构建：g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I<header> bench_highlevel_gmp.cpp libgmp.a -o bench_highlevel_gmp.exe
#include "myriad.h"
#include <gmp.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <random>
#include <chrono>
#include <algorithm>
#ifdef _WIN32
#include <windows.h>
#endif

using namespace myriad;

static volatile unsigned long long g_sink = 0;
static int g_core = -1;

static void pin_core(int c) {
#ifdef _WIN32
    if (c >= 0) {
        SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
        DWORD_PTR m = (DWORD_PTR)1 << c;
        SetThreadAffinityMask(GetCurrentThread(), m);
    }
#endif
    g_core = c;
}

static double now_ns() {
    return (double)std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

static std::string rnd_digits(int n, unsigned seed) {
    std::mt19937_64 rng(seed);
    std::string s;
    s.reserve(n);
    s.push_back((char)('1' + rng() % 9));
    for (int i = 1; i < n; i++) s.push_back((char)('0' + rng() % 10));
    return s;
}

static double median(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    size_t n = v.size();
    if (!n) return 0;
    return (n & 1) ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) * 0.5;
}

struct Row {
    std::string name;
    double ours_us, gmp_us;
    int reps, rounds;
    Row(const char *nm, double o, double g, int r, int rd)
        : name(nm), ours_us(o), gmp_us(g), reps(r), rounds(rd) {}
};

template<class F1, class F2>
static Row run_pair(const char *name, F1 ours, F2 gmp, int maxReps = 3000) {
    // warm up
    ours(); gmp();
    double t1 = now_ns(); ours(); t1 = now_ns() - t1;
    double t2 = now_ns(); gmp();  t2 = now_ns() - t2;
    double per = std::max(t1, t2);
    int reps = 1;
    if (per > 0) {
        double r = 5.0e6 / per;
        reps = (int)r;
        if (reps < 1) reps = 1;
        if (reps > maxReps) reps = maxReps;
    }
    const int rounds = 9;
    std::vector<double> vo, vg;
    vo.reserve(rounds); vg.reserve(rounds);
    for (int rd = 0; rd < rounds; rd++) {
        double a, b;
        if ((rd & 1) == 0) {
            a = now_ns(); for (int i = 0; i < reps; i++) ours(); a = now_ns() - a;
            b = now_ns(); for (int i = 0; i < reps; i++) gmp();  b = now_ns() - b;
        } else {
            b = now_ns(); for (int i = 0; i < reps; i++) gmp();  b = now_ns() - b;
            a = now_ns(); for (int i = 0; i < reps; i++) ours(); a = now_ns() - a;
        }
        vo.push_back(a / reps / 1000.0); // us/op
        vg.push_back(b / reps / 1000.0);
    }
    return Row(name, median(vo), median(vg), reps, rounds);
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    fprintf(stderr, "STAGE start\n");
    int core = -1;
    if (const char *e = std::getenv("GJ_CORE")) core = std::atoi(e);
    pin_core(core);
    std::string only = argc > 1 ? argv[1] : "";

    std::string s20a = rnd_digits(20000, 101), s20b = rnd_digits(20000, 103);
    std::string s10a = rnd_digits(10000, 102);
    std::string s40 = rnd_digits(40000, 106), s20c = rnd_digits(20000, 107);
    std::string s100a = rnd_digits(100000, 112), s100b = rnd_digits(100000, 113);
    std::string rn1 = rnd_digits(2000, 201), rd1 = rnd_digits(2000, 202);
    std::string rn2 = rnd_digits(2000, 203), rd2 = rnd_digits(2000, 204);
    std::string f50a = rnd_digits(50, 301), f50b = rnd_digits(50, 302);
    std::string f200a = rnd_digits(200, 303), f200b = rnd_digits(200, 304);

    fprintf(stderr, "STAGE strings core=%d\n", core);
    // Prepare GMP objects
    mpz_t za, zb, zc, zd, zq, zr, zg, zt;
    mpz_t z100a, z100b, z100c;
    mpz_inits(za, zb, zc, zd, zq, zr, zg, zt, (mpz_ptr)0);
    mpz_inits(z100a, z100b, z100c, (mpz_ptr)0);
    mpz_set_str(za, s20a.c_str(), 10);
    mpz_set_str(zb, s20b.c_str(), 10);
    mpz_set_str(zc, s40.c_str(), 10);
    mpz_set_str(zd, s20c.c_str(), 10);
    mpz_set_str(zt, s100a.c_str(), 10);
    mpz_set_str(z100a, s100a.c_str(), 10);
    mpz_set_str(z100b, s100b.c_str(), 10);

    fprintf(stderr, "STAGE bigints\n");
    // Our prepared BigInts
    BigInt A(s20a), B(s20b), C(s40), D(s20c);
    BigInt BigA(s100a), BigB(s100b);
    BigInt BA(s20a), BB(s20b);

    fprintf(stderr, "STAGE mpq\n");
    // MPQ
    mpq_t q1, q2, qr;
    mpq_inits(q1, q2, qr, (mpq_ptr)0);
    {
        mpz_t n, d;
        mpz_inits(n, d, (mpz_ptr)0);
        mpz_set_str(n, rn1.c_str(), 10); mpz_set_str(d, rd1.c_str(), 10);
        mpq_set_num(q1, n); mpq_set_den(q1, d); mpq_canonicalize(q1);
        mpz_set_str(n, rn2.c_str(), 10); mpz_set_str(d, rd2.c_str(), 10);
        mpq_set_num(q2, n); mpq_set_den(q2, d); mpq_canonicalize(q2);
        mpz_clears(n, d, (mpz_ptr)0);
    }
    fprintf(stderr, "STAGE bigrat\n");
    BigRat R1{BigInt(rn1), BigInt(rd1)};
    BigRat R2{BigInt(rn2), BigInt(rd2)};

    fprintf(stderr, "STAGE mpf\n");
    // MPF at 170 bits for 50 decimal digits, 670 bits for 200 decimal digits
    mpf_t m1, m2, m3, n1, n2, n3;
    mpf_inits(m1, m2, m3, n1, n2, n3, (mpf_ptr)0);
    mpf_set_prec(m1, 170); mpf_set_prec(m2, 170); mpf_set_prec(m3, 170 + 64);
    mpf_set_str(m1, f50a.c_str(), 10); mpf_set_str(m2, f50b.c_str(), 10);
    mpf_set_prec(n1, 670); mpf_set_prec(n2, 670); mpf_set_prec(n3, 670 + 64);
    mpf_set_str(n1, f200a.c_str(), 10); mpf_set_str(n2, f200b.c_str(), 10);
    BigFloat F1(f50a, 50), F2(f50b, 50);
    BigFloat G1(f200a, 200), G2(f200b, 200);

    fprintf(stderr, "STAGE run\n");
    std::vector<Row> rows;
    auto want = [&](const char *nm) { return only.empty() || only == nm; };

    if (want("parse_dec_20k")) rows.push_back(run_pair("parse_dec_20k",
        [&] { BigInt x(s20a); g_sink += x.isZero() ? 1 : 0; },
        [&] { mpz_set_str(zc, s20a.c_str(), 10); g_sink += (unsigned long long)mpz_sizeinbase(zc, 10); }, 400));

    if (want("todec_20k")) {
        char *buf = (char *)std::malloc(200000);
        rows.push_back(run_pair("todec_20k",
            [&] { std::string s = A.toDec(); g_sink += (unsigned long long)(unsigned char)s[0] + s.size(); },
            [&] { char *p = mpz_get_str(buf, 10, za); g_sink += (unsigned long long)(unsigned char)p[0]; }, 400));
        std::free(buf);
    }

    if (want("add_20k")) rows.push_back(run_pair("add_20k",
        [&] { BigInt z = A + BB; g_sink += z.isZero() ? 1 : 0; },
        [&] { mpz_add(zt, za, zb); g_sink += (unsigned long long)mpz_sizeinbase(zt, 10); }, 800));

    if (want("mul_20k")) rows.push_back(run_pair("mul_20k",
        [&] { BigInt z = A * B; g_sink += z.isZero() ? 1 : 0; },
        [&] { mpz_mul(zc, za, zb); g_sink += (unsigned long long)mpz_sizeinbase(zc, 10); }, 200));

    if (want("divmod_40k_20k")) rows.push_back(run_pair("divmod_40k_20k",
        [&] { BigInt q, r; divmod(C, D, q, r); g_sink += (unsigned long long)(q.isZero() + r.isZero()); },
        [&] { mpz_tdiv_qr(zq, zr, zc, zd); g_sink += (unsigned long long)(mpz_sizeinbase(zq, 10) + mpz_sizeinbase(zr, 10)); }, 100));

    if (want("mul_100k")) rows.push_back(run_pair("mul_100k",
        [&] { BigInt z = BigA * BigB; g_sink += z.isZero() ? 1 : 0; },
        [&] { mpz_mul(z100c, z100a, z100b); g_sink += (unsigned long long)mpz_sizeinbase(z100c, 10); }, 10));

    if (want("gcd_20k")) rows.push_back(run_pair("gcd_20k",
        [&] { BigInt g = gcd(A, B); g_sink += g.isZero() ? 1 : 0; },
        [&] { mpz_gcd(zg, za, zb); g_sink += (unsigned long long)mpz_sizeinbase(zg, 2); }, 20));

    if (want("rat_add_2k")) rows.push_back(run_pair("rat_add_2k",
        [&] { BigRat r = R1 + R2; g_sink += r.den.isZero() ? 1 : 0; },
        [&] { mpq_add(qr, q1, q2); g_sink += (unsigned long long)mpz_size(mpq_numref(qr)) + (unsigned long long)mpz_size(mpq_denref(qr)); }, 20));

    if (want("rat_mul_2k")) rows.push_back(run_pair("rat_mul_2k",
        [&] { BigRat r = R1 * R2; g_sink += r.den.isZero() ? 1 : 0; },
        [&] { mpq_mul(qr, q1, q2); g_sink += (unsigned long long)mpz_size(mpq_numref(qr)) + (unsigned long long)mpz_size(mpq_denref(qr)); }, 20));

    if (want("rat_cmp_2k")) rows.push_back(run_pair("rat_cmp_2k",
        [&] { bool b = R1 < R2; g_sink += b ? 1 : 2; },
        [&] { int c = mpq_cmp(q1, q2); g_sink += (unsigned long long)(c < 0 ? 1 : 2); }, 50));

    if (want("fadd_50")) rows.push_back(run_pair("fadd_50",
        [&] { BigFloat z = F1 + F2; g_sink += z.sig.isZero() ? 1 : 0; },
        [&] { mpf_add(m3, m1, m2); g_sink += (unsigned long long)mpf_get_prec(m3); }, 2000));

    if (want("fmul_50")) rows.push_back(run_pair("fmul_50",
        [&] { BigFloat z = F1 * F2; g_sink += z.sig.isZero() ? 1 : 0; },
        [&] { mpf_mul(m3, m1, m2); g_sink += (unsigned long long)mpf_get_prec(m3); }, 2000));

    if (want("fdiv_50")) rows.push_back(run_pair("fdiv_50",
        [&] { BigFloat z = F1 / F2; g_sink += z.sig.isZero() ? 1 : 0; },
        [&] { mpf_div(m3, m1, m2); g_sink += (unsigned long long)mpf_get_prec(m3); }, 1000));

    if (want("fadd_200")) rows.push_back(run_pair("fadd_200",
        [&] { BigFloat z = G1 + G2; g_sink += z.sig.isZero() ? 1 : 0; },
        [&] { mpf_add(n3, n1, n2); g_sink += (unsigned long long)mpf_get_prec(n3); }, 1000));

    if (want("fmul_200")) rows.push_back(run_pair("fmul_200",
        [&] { BigFloat z = G1 * G2; g_sink += z.sig.isZero() ? 1 : 0; },
        [&] { mpf_mul(n3, n1, n2); g_sink += (unsigned long long)mpf_get_prec(n3); }, 1000));

    if (want("fdiv_200")) rows.push_back(run_pair("fdiv_200",
        [&] { BigFloat z = G1 / G2; g_sink += z.sig.isZero() ? 1 : 0; },
        [&] { mpf_div(n3, n1, n2); g_sink += (unsigned long long)mpf_get_prec(n3); }, 500));

    printf("INFO|core=%d|pid=%d|gmp=%s|flags=-O2 -std=c++11 -DMYRIAD_DISABLE_PAR=1\n", core, (int)GetCurrentProcessId(), gmp_version);
    printf("%-18s %12s %12s %8s %8s\n", "workload", "ours_us", "gmp_us", "ratio", "reps");
    for (size_t i = 0; i < rows.size(); i++) {
        const Row &r = rows[i];
        printf("%-18s %12.4f %12.4f %8.4f %8d\n", r.name.c_str(), r.ours_us, r.gmp_us,
               r.gmp_us > 0 ? r.ours_us / r.gmp_us : 0.0, r.reps);
    }
    printf("SINK|%llu\n", (unsigned long long)g_sink);

    mpz_clears(za, zb, zc, zd, zq, zr, zg, zt, (mpz_ptr)0);
    mpz_clears(z100a, z100b, z100c, (mpz_ptr)0);
    mpq_clears(q1, q2, qr, (mpq_ptr)0);
    mpf_clears(m1, m2, m3, n1, n2, n3, (mpf_ptr)0);
    return 0;
}