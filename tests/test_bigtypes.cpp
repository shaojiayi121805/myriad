#include <iostream>
#include <string>
#include <vector>
#include "myriad.h"

using namespace myriad;

static int fails = 0;
static int checks = 0;

static void expectStr(const std::string &name, const std::string &got, const std::string &want) {
    checks++;
    if (got != want) {
        fails++;
        std::cerr << "[FAIL] " << name << "\n  got : " << got << "\n  want: " << want << "\n";
    }
}
static void expectTrue(const std::string &name, bool ok) {
    checks++;
    if (!ok) {
        fails++;
        std::cerr << "[FAIL] " << name << "\n";
    }
}
template <class T>
static void expectEq(const std::string &name, const T &got, const T &want) {
    checks++;
    if (!(got == want)) {
        fails++;
        std::cerr << "[FAIL] " << name << "\n";
    }
}

int main() {
    // BigInt operators
    {
        BigInt a(7), b(3);
        expectEq("BigInt +", a + b, BigInt(10));
        expectEq("BigInt -", a - b, BigInt(4));
        expectEq("BigInt *", a * b, BigInt(21));
        expectEq("BigInt /", a / b, BigInt(2));
        expectEq("BigInt %", a % b, BigInt(1));
        expectTrue("BigInt <", BigInt(2) < BigInt(3));
        expectTrue("BigInt >=", BigInt(3) >= BigInt(3));
    }

    // BigRat: parse / normalize / basic arithmetic
    {
        BigRat r1("0.1");
        expectStr("BigRat 0.1", r1.str(), "1/10");
        BigRat r2("1.25e-2");
        expectStr("BigRat 1.25e-2", r2.str(), "1/80");
        BigRat r3("-6/8");
        expectStr("BigRat -6/8", r3.str(), "-3/4");
        BigRat r4("  +15 / 21 ");
        expectStr("BigRat 15/21", r4.str(), "5/7");
        BigRat r5(BigInt(3), BigInt(9));
        expectStr("BigRat (3,9)", r5.str(), "1/3");

        expectStr("BigRat 1/3+1/6", (BigRat(1, 3) + BigRat(1, 6)).str(), "1/2");
        expectStr("BigRat 1/3-1/6", (BigRat(1, 3) - BigRat(1, 6)).str(), "1/6");
        expectStr("BigRat 1/3*3/2", (BigRat(1, 3) * BigRat(3, 2)).str(), "1/2");
        expectStr("BigRat 1/3/(2/5)", (BigRat(1, 3) / BigRat(2, 5)).str(), "5/6");
        expectStr("BigRat -num", (-BigRat(2, 3)).str(), "-2/3");
        expectTrue("BigRat cmp", BigRat(1, 3) < BigRat(1, 2));
        expectTrue("BigRat cmp2", BigRat(-1, 2) < BigInt(0));
        expectStr("BigRat toDecimal 1/3", BigRat(1, 3).toDecimal(10), "0.3333333333");
        expectStr("BigRat toDecimal 2/3", BigRat(2, 3).toDecimal(5), "0.66667");
        expectEq("BigRat from float", BigFloat("2.5").toBigRat(), BigRat(5, 2));
        expectEq("BigRat to int trunc", BigRat(-7, 2).truncToBigInt(), BigInt(-3));
        expectTrue("BigRat isInt", BigRat(6, 3).isInt());
    }

    // BigFloat: parse / print / rounding
    {
        expectStr("BF 0", BigFloat("0").str(), "0");
        expectStr("BF 123.4500", BigFloat("123.4500").str(), "123.45");
        expectStr("BF .5", BigFloat(".5").str(), "0.5");
        expectStr("BF -1.25e2", BigFloat("-1.25e2").str(), "-125");
        expectStr("BF 1e-3", BigFloat("1e-3").str(), "0.001");
        expectStr("BF 1.23e-2", BigFloat("1.23e-2").str(), "0.0123");
        expectStr("BF 1e200000", BigFloat("1e200000").str(), "1e+200000");
        expectStr("BF 0.123456789 p5", BigFloat("0.123456789", 5).str(), "0.12346");
        expectStr("BF 99999 p3", BigFloat("99999", 3).str(), "100000");
        expectStr("BF -0.00012", BigFloat("-0.00012").str(), "-0.00012");
        expectStr("BF sci", BigFloat("12345").toScientific(), "1.2345e+4");
        expectStr("BF sci neg", BigFloat("-0.0012").toScientific(), "-1.2e-3");
        expectTrue("BF == after normalize", BigFloat("1.0") == BigFloat("1"));
        expectTrue("BF == scientific", BigFloat("1000") == BigFloat("1e3"));
    }

    // BigFloat arithmetic
    {
        BigFloat a("0.1"), b("0.2");
        expectStr("BF 0.1+0.2", (a + b).str(), "0.3");
        expectTrue("BF 0.1+0.2 == 0.3", (a + b) == BigFloat("0.3"));
        expectStr("BF 1/3 p10", (BigFloat(1, 10) / BigFloat(3, 10)).str(), "0.3333333333");
        expectStr("BF 2/3 p5", (BigFloat(2, 5) / BigFloat(3, 5)).str(), "0.66667");
        expectStr("BF 1/2", (BigFloat("1") / BigFloat("2")).str(), "0.5");
        expectStr("BF 1.5*2", (BigFloat("1.5") * BigFloat("2")).str(), "3");
        expectStr("BF 1/8", (BigFloat("1") / BigFloat("8")).str(), "0.125");
        expectStr("BF neg sum", (BigFloat("-0.1") + BigFloat("-0.2")).str(), "-0.3");
        expectStr("BF cancellation", (BigFloat("1.2345") - BigFloat("1.2344")).str(), "0.0001");
        expectStr("BF small add", (BigFloat("1.23") + BigFloat("4.5e-3")).str(), "1.2345");
        expectStr("BF 10/4", (BigFloat("10") / BigFloat("4")).str(), "2.5");
        expectStr("BF 1/7 p20", (BigFloat(1, 20) / BigFloat(7, 20)).str(), "0.14285714285714285714");
        expectTrue("BF huge add", (BigFloat("1e1000") + BigFloat("1e-1000")) == BigFloat("1e1000"));
        expectTrue("BF huge sub", (BigFloat("1e1000") - BigFloat("1e-1000")) == BigFloat("1e1000"));
        expectTrue("BF compare", BigFloat("1.2") < BigFloat("1.3"));
        expectTrue("BF compare neg", BigFloat("-1.3") < BigFloat("-1.2"));
        expectStr("BF abs", absBigFloat(BigFloat("-1.25")).str(), "1.25");
        expectStr("BF -neg", (-BigFloat("2.5")).str(), "-2.5");
        BigFloat pr("1.23456789", 8);
        pr.setPrecision(5);
        expectStr("BF setPrecision", pr.str(), "1.2346");
    }

    // BigFloat <-> BigInt / BigRat
    {
        expectEq("BF trunc 2.9", BigFloat("2.9").truncToBigInt(), BigInt(2));
        expectEq("BF round 2.9", BigFloat("2.9").roundToBigInt(), BigInt(3));
        expectEq("BF round 2.5", BigFloat("2.5").roundToBigInt(), BigInt(3));
        expectEq("BF round -2.5", BigFloat("-2.5").roundToBigInt(), BigInt(-3));
        expectEq("BF trunc -2.9", BigFloat("-2.9").truncToBigInt(), BigInt(-2));
        expectEq("BF round -2.9", BigFloat("-2.9").roundToBigInt(), BigInt(-3));
        expectEq("BF trunc 1e3", BigFloat("1e3").truncToBigInt(), BigInt(1000));
        expectEq("BF trunc 0.001", BigFloat("0.001").truncToBigInt(), BigInt(0));
        BigFloat f("123.456");
        expectEq("BF toBigRat", f.toBigRat(), BigRat(123456, 1000));
        expectEq("ToBigFloat BigInt", ToBigFloat(BigInt(7), 10), BigFloat(7, 10));
        expectEq("ToBigRat BigInt", ToBigRat(BigInt(7)), BigRat(7));
        expectEq("ToBigRat BigFloat", ToBigRat(BigFloat("2.5")), BigRat(5, 2));
        expectEq("ToBigInt BigRat", ToBigInt(BigRat(-7, 2)), BigInt(-3));
        expectEq("ToBigInt BigFloat", ToBigInt(BigFloat("-7.5")), BigInt(-7));
    }

    // 边界与舍入
    {
        expectStr("BF p2 tie 0.125", BigFloat("0.125", 2).str(), "0.13");
        expectStr("BF p2 tie -0.125", BigFloat("-0.125", 2).str(), "-0.13");
        expectStr("BF p4 123456789", BigFloat("123456789", 4).str(), "123500000");
        expectStr("BF p4 123440000", BigFloat("123440000", 4).str(), "123400000");
        expectStr("BF div 1/8 p2", (BigFloat(1, 2) / BigFloat(8, 2)).str(), "0.13");
        expectStr("BF div -1/8 p2", (BigFloat(-1, 2) / BigFloat(8, 2)).str(), "-0.13");
        expectStr("BF div 1/16 p2", (BigFloat(1, 2) / BigFloat(16, 2)).str(), "0.063");
        expectEq("BF round huge neg exp", BigFloat("9.999e-2000000").roundToBigInt(), BigInt(0));
        expectEq("BF round small 0.5", BigFloat("0.5").roundToBigInt(), BigInt(1));
        expectEq("BF round small -0.5", BigFloat("-0.5").roundToBigInt(), BigInt(-1));
        expectEq("BF round small 0.499", BigFloat("0.499").roundToBigInt(), BigInt(0));
        expectEq("BF round small -0.499", BigFloat("-0.499").roundToBigInt(), BigInt(0));
        expectTrue("BF huge tiny add unchanged", (BigFloat("1.23456789") + BigFloat("1e-2000000")) == BigFloat("1.23456789"));
        expectTrue("BF huge tiny sub unchanged", (BigFloat("1.23456789") - BigFloat("1e-2000000")) == BigFloat("1.23456789"));
        expectStr("BF huge exp sci", BigFloat("1e2000000").str(), "1e+2000000");
        expectStr("BF parse + sign", BigFloat(" +12.5e-1 ").str(), "1.25");
        expectStr("BF 0.000", BigFloat("-0.000").str(), "0");
        BigFloat fa("1.2345"), fb("6.789");
        expectTrue("BF operator !=", fa != fb);
        expectTrue("BF operator <=", BigFloat("1.2") <= BigFloat("1.2"));
        expectTrue("BF operator >", BigFloat("1.3") > BigFloat("1.2"));
        expectTrue("BF operator >=", BigFloat("1.3") >= BigFloat("1.3"));
        expectTrue("BF mixed BigInt == ", BigFloat("7") == BigInt(7));
    }

    // BigFloat precision of 1/3
    {
        BigFloat f = BigFloat(1) / BigFloat(3);
        std::string s = f.str();
        expectTrue("BF 1/3 50 digits length", s.size() == 52 && s.substr(0, 2) == "0.");
        bool all3 = true;
        for (size_t i = 2; i < s.size(); i++) if (s[i] != '3') all3 = false;
        expectTrue("BF 1/3 50 digits all 3", all3);
    }

    std::cout << "checks=" << checks << " fails=" << fails << "\n";
    return fails ? 1 : 0;
}