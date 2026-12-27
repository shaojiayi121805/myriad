// 2026-12-27 fuzz regression:
//   BUG A (severity): isProbablePrime / nextPrime misjudge Fermat composites
//       F6=2^64+1, F7=2^128+1, F8=2^256+1 as prime; nextPrime(2^64-1) returns
//       composite 2^64+1 instead of 2^64+13.
//   BUG B (high): powMod on even modulus with v2(m)>=65 and odd part >1 returns
//       a wrong residue (Newton inverse written as x*(2-a*x^2) instead of
//       x*(2-a*x)).
// Reference values are hardcoded from Python pow(a,e,m); no GMP dependency.
#include <cstdio>
#include <string>
#include "myriad.h"

using namespace myriad;

static int g_checks = 0, g_failed = 0;

static void check(bool ok, const std::string &name, const std::string &detail = "") {
    ++g_checks;
    if (!ok) {
        ++g_failed;
        std::printf("FAIL: %s %s\n", name.c_str(), detail.c_str());
    } else {
        std::printf("PASS: %s\n", name.c_str());
    }
}

// F_n = 2^(2^n) + 1
static BigInt fermat(int n) {
    BigInt x(1ULL);
    x.shlBitsInPlace((size_t)(1ULL << n));
    x.addSmallInPlace(1);
    return x;
}

// modulus = 2^k * odd
static BigInt modEven(u64 k, u64 odd) {
    BigInt m(1ULL);
    m.shlBitsInPlace((size_t)k);
    if (odd != 1) m = mulSmall(m, odd);
    return m;
}

struct BCase {
    const char *name;
    u64 k;
    u64 odd;
    u64 a;
    u64 e;
    const char *expect;
};

static const BCase bcases[] = {
    // v2(m)=70, odd=3 (>1)
    {"powMod m=2^70*3", 70, 3, 123457, 65537, "2733094544962140365377"},
    // v2(m)=66, odd=5
    {"powMod m=2^66*5", 66, 5, 123457, 65537, "150550374642803139137"},
    // v2(m)=128, odd=7
    {"powMod m=2^128*7", 128, 7, 987654321, 30000,
     "1823200181427162595774702250008095340801"},
    // pure power of two (odd=1): inverse is trivial, must stay correct
    {"powMod m=2^70 (pure 2-power)", 70, 1, 123457, 65537,
     "371911303527317758529"},
    // boundary v2=64
    {"powMod m=2^64*3", 64, 3, 123457, 65537, "21423166126836277825"},
    // boundary v2=65
    {"powMod m=2^65*3", 65, 3, 123457, 65537, "76763398347964932673"},
};

int main() {
    // ---------- BUG A: Fermat composites must be rejected ----------
    BigInt f6 = fermat(6);
    BigInt f7 = fermat(7);
    BigInt f8 = fermat(8);
    check(!isProbablePrime(f6, 20), "F6=2^64+1 judged composite", f6.toDec());
    check(!isProbablePrime(f7, 20), "F7=2^128+1 judged composite", f7.toDec());
    check(!isProbablePrime(f8, 20), "F8=2^256+1 judged composite", f8.toDec());

    // Factor cross-check against known decompositions (sanity that these are the
    // right Fermat numbers).
    check(modSmall(f6, 274177u) == 0, "F6 divisible by 274177");
    check(modSmall(f7, 59649589127497217u) == 0, "F7 divisible by its known factor");

    // nextPrime(2^64-1) must be 2^64+13, not composite 2^64+1.
    BigInt n1(std::string("18446744073709551615")); // 2^64-1
    BigInt np = nextPrime(n1);
    check(np.toDec() == "18446744073709551629",
          "nextPrime(2^64-1) == 2^64+13", np.toDec());

    // Known primes must still pass.
    check(isProbablePrime(BigInt(2ULL), 20), "prime 2");
    check(isProbablePrime(BigInt(3ULL), 20), "prime 3");
    check(isProbablePrime(BigInt(5ULL), 20), "prime 5");
    check(isProbablePrime(BigInt(7ULL), 20), "prime 7");
    check(isProbablePrime(BigInt(std::string("2305843009213693951")), 20),
          "prime 2^61-1");
    check(isProbablePrime(BigInt(std::string("170141183460469231731687303715884105727")), 20),
          "prime 2^127-1");
    check(isProbablePrime(BigInt(std::string(
              "68647976601306097149819007990813932172694353001433054093944634591"
              "8554318339765605212255964066145455497729631139148085803712198799"
              "9716643812574028291115057151")),
          20),
          "prime 2^521-1");

    // Known composites must stay rejected (incl. Carmichael 561, strong
    // pseudoprime base 2 2047=23*89).
    check(!isProbablePrime(BigInt(9ULL), 20), "composite 9");
    check(!isProbablePrime(BigInt(15ULL), 20), "composite 15");
    check(!isProbablePrime(BigInt(25ULL), 20), "composite 25");
    check(!isProbablePrime(BigInt(561ULL), 20), "Carmichael 561");
    check(!isProbablePrime(BigInt(2047ULL), 20), "2047=23*89");

    // ---------- BUG B: powMod even modulus ----------
    for (size_t i = 0; i < sizeof(bcases) / sizeof(bcases[0]); ++i) {
        const BCase &c = bcases[i];
        BigInt m = modEven(c.k, c.odd);
        BigInt r = powMod(BigInt(c.a), BigInt(c.e), m);
        check(r.toDec() == std::string(c.expect), c.name,
              r.toDec() + " != " + c.expect);
    }

    std::printf("\nchecks=%d failed=%d\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
