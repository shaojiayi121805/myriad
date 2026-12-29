// Dedicated ext-backend correctness cross-check: GJ-ISA / GJ-JIT vs the host
// myriad::BigInt and scalar (u128) expected values.
//
// Covers scalar (s), limb-vector (m) and bigint (b) ISA domains, the template
// JIT kernels (jschool / jaddc / jsubc / jntt) against both the interpreter and
// independent oracles, with a fixed-seed RNG plus boundary shapes (empty / 1
// limb / carry chain / odd-even length).
//
// Build: g++ -O2 -std=c++11 -I . tests/test_ext_isa_jit.cpp -o test_ext_isa_jit.exe
// Exit 0 on all checks pass, 1 otherwise.
#include "../extensions/isa_jit/isa/gj_isa.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <random>
#include <string>
#include <vector>

using gjisa::u64;
using gjisa::Module;
using gjisa::VM;
namespace detail = gjisa::detail;
using gjjit::Engine;
using gjjit::JitPolicy;

static int g_checks = 0;
static int g_fails = 0;

static void check(bool ok, const std::string &what) {
    g_checks++;
    if (!ok) { std::cout << "FAIL: " << what << "\n"; g_fails++; }
}

static std::mt19937_64 rng(0x9E3779B97F4A7C15ULL);

static std::vector<u64> trimv(std::vector<u64> v) {
    while (!v.empty() && v.back() == 0) v.pop_back();
    return v;
}
static bool eqVec(const std::vector<u64> &a, const std::vector<u64> &b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin());
}

// style: 0 random, 1 all-ones (carry chain), 2 single top limb, 3 all ones-limb, 4 low-32-bit
static std::vector<u64> makeVec(int len, int style) {
    std::vector<u64> v;
    if (len <= 0) return v;
    v.resize((size_t)len);
    for (int i = 0; i < len; i++) {
        if (style == 1) v[i] = ~0ULL;
        else if (style == 2) v[i] = (i == len - 1) ? 1ULL : 0ULL;
        else if (style == 3) v[i] = 1ULL;
        else if (style == 4) v[i] = rng() & ((1ULL << 32) - 1);
        else v[i] = rng();
    }
    return trimv(v);
}

// initM/initS are index aligned: vm.m[i] = initM[i], vm.s[i] = initS[i].
static VM runAsm(const std::string &src,
                 const std::vector<std::vector<u64> > &initM,
                 const std::vector<u64> &initS, bool cin, JitPolicy pol) {
    Module mod = gjisa::assemble(src);
    VM vm;
    vm.mod = &mod;
    for (size_t i = 0; i < initM.size() && i < 16; i++) vm.m[i] = initM[i];
    for (size_t i = 0; i < initS.size() && i < 16; i++) vm.s[i] = initS[i];
    vm.cf = cin;
    vm.jit.setPolicy(pol);
    vm.run();
    return vm;
}

// ---------------- scalar (s-domain) instructions ----------------

static void testScalar() {
    for (int iter = 0; iter < 24; iter++) {
        u64 a = rng(), b = rng(), c = rng();
        unsigned __int128 p = (unsigned __int128)a * b;
        int sh = (int)(rng() & 63);

        {
            std::string src = "ldi s0, " + std::to_string(a) + "\nldi s1, " + std::to_string(b) +
                              "\nadd s2, s0, s1\nhalt\n";
            VM vm = runAsm(src, std::vector<std::vector<u64> >(), std::vector<u64>(), false, JitPolicy::Off);
            check(vm.s[2] == a + b && vm.cf == (a + b < a), "scalar add");
        }
        {
            std::string src = "ldi s0, " + std::to_string(a) + "\nldi s1, " + std::to_string(b) +
                              "\nsub s2, s0, s1\nhalt\n";
            VM vm = runAsm(src, std::vector<std::vector<u64> >(), std::vector<u64>(), false, JitPolicy::Off);
            check(vm.s[2] == a - b && vm.cf == (a < b), "scalar sub");
        }
        {
            std::string src = "ldi s0, " + std::to_string(a) + "\nldi s1, " + std::to_string(b) +
                              "\nmul s2, s0, s1\nmulhi s3, s0, s1\nhalt\n";
            VM vm = runAsm(src, std::vector<std::vector<u64> >(), std::vector<u64>(), false, JitPolicy::Off);
            check(vm.s[2] == (u64)p && vm.s[3] == (u64)(p >> 64), "scalar mul/mulhi");
        }
        {
            std::string src = "ldi s0, " + std::to_string(a) + "\nldi s1, " + std::to_string(b) +
                              "\nldi s3, " + std::to_string(c) +
                              "\nmuladd s2, s0, s1, s3\nhalt\n";
            VM vm = runAsm(src, std::vector<std::vector<u64> >(), std::vector<u64>(), false, JitPolicy::Off);
            unsigned __int128 z = p + c;
            check(vm.s[2] == (u64)z, "scalar muladd");
        }
        {
            std::string src = "ldi s0, " + std::to_string(a) + "\nldi s1, " + std::to_string(b) +
                              "\nand s2, s0, s1\nhalt\n";
            VM vm = runAsm(src, std::vector<std::vector<u64> >(), std::vector<u64>(), false, JitPolicy::Off);
            check(vm.s[2] == (a & b), "scalar and");
        }
        {
            std::string src = "ldi s0, " + std::to_string(a) + "\nldi s1, " + std::to_string(b) +
                              "\nor s2, s0, s1\nhalt\n";
            VM vm = runAsm(src, std::vector<std::vector<u64> >(), std::vector<u64>(), false, JitPolicy::Off);
            check(vm.s[2] == (a | b), "scalar or");
        }
        {
            std::string src = "ldi s0, " + std::to_string(a) + "\nldi s1, " + std::to_string(b) +
                              "\nxor s2, s0, s1\nhalt\n";
            VM vm = runAsm(src, std::vector<std::vector<u64> >(), std::vector<u64>(), false, JitPolicy::Off);
            check(vm.s[2] == (a ^ b), "scalar xor");
        }
        {
            std::string src = "ldi s1, " + std::to_string(a) + "\nldi s4, " + std::to_string((u64)sh) +
                              "\nshl s2, s1, s4\nhalt\n";
            VM vm = runAsm(src, std::vector<std::vector<u64> >(), std::vector<u64>(), false, JitPolicy::Off);
            check(vm.s[2] == (a << sh), "scalar shl");
        }
        {
            std::string src = "ldi s1, " + std::to_string(a) + "\nldi s4, " + std::to_string((u64)sh) +
                              "\nshr s2, s1, s4\nhalt\n";
            VM vm = runAsm(src, std::vector<std::vector<u64> >(), std::vector<u64>(), false, JitPolicy::Off);
            check(vm.s[2] == (a >> sh), "scalar shr");
        }
        {
            std::string src = "ldi s0, " + std::to_string(a) + "\nldi s1, " + std::to_string(b) +
                              "\ncmp s0, s1\nhalt\n";
            VM vm = runAsm(src, std::vector<std::vector<u64> >(), std::vector<u64>(), false, JitPolicy::Off);
            check(vm.zf == (a == b) && vm.cf == (a < b), "scalar cmp");
        }
        {
            std::string src = "ldi s1, " + std::to_string(a) + "\nbitlen s2, s1\nctz s3, s1\nhalt\n";
            VM vm = runAsm(src, std::vector<std::vector<u64> >(), std::vector<u64>(), false, JitPolicy::Off);
            u64 expBit = a ? (64u - (u64)__builtin_clzll(a)) : 0;
            u64 expCtz = a ? (u64)__builtin_ctzll(a) : 64;
            check(vm.s[2] == expBit && vm.s[3] == expCtz, "scalar bitlen/ctz");
        }
    }
}

// ---------------- limb-vector (m-domain) instructions ----------------

static void testLimb() {
    int lens[] = {0, 1, 2, 3, 4, 5, 8};
    for (size_t li = 0; li < sizeof(lens) / sizeof(lens[0]); li++) {
        int len = lens[li];
        for (int style = 0; style < 5; style++) {
            std::vector<u64> a = makeVec(len, style);
            std::vector<u64> b = makeVec(len, (style + 1) % 5);
            u64 k = rng();
            std::string tag = "len=" + std::to_string(len) + " style=" + std::to_string(style);

            // m1 = a, m2 = b
            std::vector<std::vector<u64> > m12(3);
            m12[1] = a; m12[2] = b;

            // madd vs BigInt add
            {
                VM vm = runAsm("madd m0, m1, m2\nhalt\n", m12, std::vector<u64>(), false, JitPolicy::Off);
                myriad::BigInt BA = detail::vecToBig(a), BB = detail::vecToBig(b);
                std::vector<u64> exp = detail::bigToVec(myriad::add(BA, BB));
                check(eqVec(vm.m[0], exp), "limb madd " + tag);
            }
            // msub vs reference limb subtraction (keep a >= b numerically)
            {
                std::vector<u64> aa = a, bb = b;
                if (detail::bitlenVec(bb) > detail::bitlenVec(aa)) std::swap(aa, bb);
                bool br = false;
                std::vector<u64> exp = detail::subVec(aa, bb, br);
                std::vector<std::vector<u64> > mm(3); mm[1] = aa; mm[2] = bb;
                VM vm = runAsm("msub m0, m1, m2\nhalt\n", mm, std::vector<u64>(), false, JitPolicy::Off);
                check(eqVec(vm.m[0], exp) && vm.ok == !br, "limb msub " + tag);
            }
            // mmul1: m1 = a, s2 = k
            {
                std::vector<u64> exp = detail::mul1Vec(a, k);
                std::vector<std::vector<u64> > mm(3); mm[1] = a;
                std::vector<u64> ss(3, 0); ss[2] = k;
                VM vm = runAsm("mmul1 m0, m1, s2\nhalt\n", mm, ss, false, JitPolicy::Off);
                check(eqVec(vm.m[0], exp), "limb mmul1 " + tag);
            }
            // maddmul1: m1 = a, m2 = b, s2 = k  ->  a + b*k
            {
                std::vector<u64> p = detail::mul1Vec(b, k);
                bool c = false;
                std::vector<u64> exp = detail::addVec(a, p, c);
                std::vector<u64> ss(3, 0); ss[2] = k;
                VM vm = runAsm("maddmul1 m0, m1, m2, s2\nhalt\n", m12, ss, false, JitPolicy::Off);
                check(eqVec(vm.m[0], exp), "limb maddmul1 " + tag);
            }
            // mshl by one whole limb
            {
                u64 bits = 64;
                myriad::BigInt BA = detail::vecToBig(a);
                BA.shlBitsInPlace((size_t)bits);
                std::vector<u64> exp = detail::bigToVec(BA);
                std::vector<std::vector<u64> > mm(3); mm[1] = a;
                std::vector<u64> ss(3, 0); ss[2] = bits;
                VM vm = runAsm("mshl m0, m1, s2\nhalt\n", mm, ss, false, JitPolicy::Off);
                check(eqVec(vm.m[0], exp), "limb mshl " + tag);
            }
            // mbitlen
            {
                std::vector<std::vector<u64> > mm(3); mm[1] = a;
                VM vm = runAsm("mbitlen s2, m1\nhalt\n", mm, std::vector<u64>(), false, JitPolicy::Off);
                check(vm.s[2] == (u64)detail::bitlenVec(a), "limb mbitlen " + tag);
            }
            // mcmp
            {
                int c = 0;
                if (a.size() != b.size()) c = a.size() < b.size() ? -1 : 1;
                else for (size_t i = a.size(); i-- > 0;) if (a[i] != b[i]) { c = a[i] < b[i] ? -1 : 1; break; }
                VM vm = runAsm("mcmp s0, m1, m2\nhalt\n", m12, std::vector<u64>(), false, JitPolicy::Off);
                check(vm.s[0] == (u64)(long long)c, "limb mcmp " + tag);
            }
        }
    }
}

// ---------------- bigint (b-domain) instructions ----------------

static void testBigint() {
    const char *cases[][2] = {
        {"123456789012345678901234567890", "98765432109876543210"},
        {"1", "1"}, {"0", "12345"}, {"18446744073709551615", "18446744073709551616"},
        {"340282366920938463463374607431768211455", "123456789123456789123456789"}
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        myriad::BigInt A(cases[i][0]), B(cases[i][1]);
        {
            std::string src = std::string("bld b0, \"") + cases[i][0] + "\"\nbld b1, \"" + cases[i][1] +
                              "\"\nbadd b2, b0, b1\noutb b2\nhalt\n";
            VM vm = runAsm(src, std::vector<std::vector<u64> >(), std::vector<u64>(), false, JitPolicy::Off);
            check(vm.out.size() == 1 && vm.out[0] == myriad::add(A, B).toDec(), "bigint badd");
        }
        {
            myriad::BigInt hi = A, lo = B;
            if (myriad::cmp(hi, lo) < 0) { hi = B; lo = A; }
            std::string src = std::string("bld b0, \"") + hi.toDec() + "\"\nbld b1, \"" + lo.toDec() +
                              "\"\nbsub b2, b0, b1\noutb b2\nhalt\n";
            VM vm = runAsm(src, std::vector<std::vector<u64> >(), std::vector<u64>(), false, JitPolicy::Off);
            check(vm.out.size() == 1 && vm.out[0] == myriad::sub(hi, lo).toDec(), "bigint bsub");
        }
        {
            std::string src = std::string("bld b0, \"") + cases[i][0] + "\"\nbld b1, \"" + cases[i][1] +
                              "\"\nbmul b2, b0, b1\noutb b2\nhalt\n";
            VM vm = runAsm(src, std::vector<std::vector<u64> >(), std::vector<u64>(), false, JitPolicy::Off);
            check(vm.out.size() == 1 && vm.out[0] == myriad::mul(A, B).toDec(), "bigint bmul");
        }
        {
            std::string src = std::string("bld b0, \"") + cases[i][0] + "\"\nbld b1, \"" + cases[i][1] +
                              "\"\nbgcd b2, b0, b1\noutb b2\nhalt\n";
            VM vm = runAsm(src, std::vector<std::vector<u64> >(), std::vector<u64>(), false, JitPolicy::Off);
            check(vm.out.size() == 1 && vm.out[0] == myriad::gcd(A, B).toDec(), "bigint bgcd");
        }
    }
    {
        std::string src = "bld b12, \"3\"\nbld b11, \"17\"\nbmodinv b13, b12, b11\noutb b13\nhalt\n";
        VM vm = runAsm(src, std::vector<std::vector<u64> >(), std::vector<u64>(), false, JitPolicy::Off);
        myriad::BigInt inv;
        bool ok = myriad::modInverse(myriad::BigInt(3), myriad::BigInt(17), inv);
        check(vm.ok && vm.out.size() == 1 && vm.out[0] == inv.toDec() && ok, "bigint bmodinv");
    }
    {
        std::string src = "bld b12, \"3\"\nbld b14, \"10\"\nbld b11, \"17\"\nbpowmod b15, b12, b14, b11\noutb b15\nhalt\n";
        VM vm = runAsm(src, std::vector<std::vector<u64> >(), std::vector<u64>(), false, JitPolicy::Off);
        check(vm.out.size() == 1 && vm.out[0] ==
              myriad::powMod(myriad::BigInt(3), myriad::BigInt(10), myriad::BigInt(17)).toDec(),
              "bigint bpowmod");
    }
}

// ---------------- template JIT kernels ----------------

static void checkJitMul(const std::vector<u64> &a, const std::vector<u64> &b, const std::string &tag) {
    std::vector<u64> ref = detail::mulSchoolRef(a, b);
    myriad::BigInt BA = detail::vecToBig(a), BB = detail::vecToBig(b);
    std::vector<u64> big = detail::bigToVec(myriad::mul(BA, BB));
    check(eqVec(ref, big), tag + " mul school==bigint oracle");

    std::vector<std::vector<u64> > mm(3); mm[1] = a; mm[2] = b;
    VM vi = runAsm("jschool m0, m1, m2\nhalt\n", mm, std::vector<u64>(), false, JitPolicy::Off);
    check(eqVec(vi.m[0], ref), tag + " jschool interpreter");

    VM vj = runAsm("jschool m0, m1, m2\nhalt\n", mm, std::vector<u64>(), false, JitPolicy::Auto);
    check(eqVec(vj.m[0], ref), tag + " jschool jit path");

    Engine e;
    std::vector<u64> out;
    bool used = e.executeMul(a, b, out);
    if (used) check(eqVec(out, ref), tag + " engine executeMul");
}

static void checkJitAddc(const std::vector<u64> &a, const std::vector<u64> &b, bool cin, const std::string &tag) {
    std::vector<u64> ref; bool refc = false;
    detail::addcRef(a, b, cin, ref, refc);
    std::vector<std::vector<u64> > mm(3); mm[1] = a; mm[2] = b;

    VM vi = runAsm("jaddc m0, m1, m2\nhalt\n", mm, std::vector<u64>(), cin, JitPolicy::Off);
    check(eqVec(vi.m[0], ref) && vi.cf == refc, tag + " jaddc interpreter");

    VM vj = runAsm("jaddc m0, m1, m2\nhalt\n", mm, std::vector<u64>(), cin, JitPolicy::Auto);
    check(eqVec(vj.m[0], ref) && vj.cf == refc, tag + " jaddc jit path");

    Engine e;
    std::vector<u64> out; bool cout = false;
    bool used = e.executeAddc(a, b, cin, out, cout);
    if (used) check(eqVec(out, ref) && cout == refc, tag + " engine executeAddc");
}

static void checkJitSubc(const std::vector<u64> &a, const std::vector<u64> &b, bool bin, const std::string &tag) {
    std::vector<u64> ref; bool refb = false;
    detail::subcRef(a, b, bin, ref, refb);
    std::vector<std::vector<u64> > mm(3); mm[1] = a; mm[2] = b;
    VM vi = runAsm("jsubc m0, m1, m2\nhalt\n", mm, std::vector<u64>(), bin, JitPolicy::Off);
    check(eqVec(vi.m[0], ref) && vi.cf == refb, tag + " jsubc interpreter");
}

static void checkJitNtt(u64 u, u64 v, u64 w, u64 p, const std::string &tag) {
    std::vector<u64> U(1, u), V(1, v), W(1, w), ox, oy;
    bool okv = false, cfv = false, zfv = false;
    detail::nttButterflyRef(U, V, W, p, ox, oy, okv, cfv, zfv);

    std::string src = "ldi s15, " + std::to_string(p) + "\njntt m0, m1, m2\nhalt\n";
    std::vector<std::vector<u64> > mm(3); mm[1] = U; mm[2] = V; mm[0] = U;
    // m0 = U operand, m1 = V, m2 = W (jntt reads x0=U, x1=V, x2=W)
    mm[0] = U; mm[1] = V; mm[2] = W;

    VM vi = runAsm(src, mm, std::vector<u64>(), false, JitPolicy::Off);
    check(vi.ok && eqVec(vi.m[0], ox) && eqVec(vi.m[1], oy), tag + " jntt interpreter");

    VM vj = runAsm(src, mm, std::vector<u64>(), false, JitPolicy::Auto);
    check(vj.ok && eqVec(vj.m[0], ox) && eqVec(vj.m[1], oy), tag + " jntt jit path");

    Engine e;
    u64 nu = 0, nv = 0;
    bool used = e.executeNtt(u, v, w, p, nu, nv);
    if (used) check(nu == (ox.empty() ? 0 : ox[0]) && nv == (oy.empty() ? 0 : oy[0]), tag + " engine executeNtt");
}

static void testJit() {
    int lens[] = {0, 1, 2, 3, 4, 5, 8};
    for (size_t li = 0; li < sizeof(lens) / sizeof(lens[0]); li++) {
        int len = lens[li];
        for (int style = 0; style < 5; style++) {
            std::vector<u64> a = makeVec(len, style);
            std::vector<u64> b = makeVec(len, (style + 2) % 5);
            std::string tag = "mul len=" + std::to_string(len) + " style=" + std::to_string(style);
            checkJitMul(a, b, tag);
            checkJitAddc(a, b, false, "addc0 " + tag);
            checkJitAddc(a, b, true, "addc1 " + tag);
            checkJitSubc(a, b, false, "subc0 " + tag);
        }
    }
    const u64 P = 998244353ULL;
    for (int i = 0; i < 12; i++) {
        u64 u = rng() % P, v = rng() % P, w = rng() % P;
        checkJitNtt(u, v, w, P, "ntt " + std::to_string(i));
    }
}

int main() {
    try {
        testScalar();
        testLimb();
        testBigint();
        testJit();
    } catch (const std::exception &e) {
        std::cout << "EXT_ISA_JIT_EXCEPTION: " << e.what() << "\n";
        return 1;
    }
    std::cout << "EXT_ISA_JIT_OK checks=" << g_checks << " fail=" << g_fails << "\n";
    return g_fails == 0 ? 0 : 1;
}
