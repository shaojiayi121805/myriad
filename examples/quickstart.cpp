#include <iostream>
#include "myriad.h"

using namespace myriad;

int main() {
    // BigInt: arbitrary-precision integer
    BigInt a("123456789012345678901234567890");
    BigInt b("98765432109876543210");
    BigInt p = a * b;
    std::cout << "a * b = " << p.toDec() << "\n";

    // BigRat: exact rational number (auto-reduced)
    BigRat q = BigRat("1/3") + BigRat("1/6");
    std::cout << "1/3 + 1/6 = " << q.str() << "\n";

    // BigFloat: decimal floating-point with a precision cap (50 significant digits)
    BigFloat x("0.1", 50);
    BigFloat y("0.2", 50);
    BigFloat z = x + y;
    std::cout << "0.1 + 0.2 = " << z.str() << "\n";

    // Conversions and common integer helpers
    BigFloat oneThird(BigRat(1, 3), 20);
    std::cout << "1/3 (20 digits) = " << oneThird.str() << "\n";
    std::cout << "gcd(a, b) = " << gcd(a, b).toDec() << "\n";
    std::cout << "a mod 97 = " << mod(a, BigInt(97)).toDec() << "\n";
    return 0;
}