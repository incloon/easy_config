#include "common_test_header.h"
#include <interpreter.hpp>

#include <cmath>
#include <type_traits>

namespace
{
	template<class T>
	void compare(const char* source, T expected)
	{
		INFO(source);
		ezcfg::Interpreter itp(source, false);
		auto actual = itp.parseExpression();
		CHECK(actual.visit([&](auto value) {
			if constexpr (std::is_same_v<T, decltype(value)>)
			{
				if constexpr (std::is_floating_point_v<T>)
					if (expected == 0) return value == 0 && std::signbit(value) == std::signbit(expected);
				return value == expected;
			}
			else return false;
		}));
	}

	template<class T>
	void compareInitializer(const char* source, T expected)
	{
		INFO(source);
		ezcfg::Interpreter itp(source, false);
		T actual{};
		itp.parse(actual);
		CHECK(actual == expected);
	}
}

#define COMPARE(...) compare(#__VA_ARGS__, (__VA_ARGS__))
#define INITIALIZER(T, ...) do { T expected __VA_ARGS__; compareInitializer(#__VA_ARGS__, expected); } while (false)

TEST_CASE("numeric literals match compiler types and values")
{
	COMPARE(true);
	COMPARE('\n');
	COMPARE(0);
	COMPARE(2'147'483'648);
	COMPARE(0xffff'ffff);
	COMPARE(0xffff'ffffL);
	COMPARE(0177'777u);
	COMPARE(0b10'001LLu);
	COMPARE(0xffff'ffff'ffff'ffffULL);
	COMPARE(12z);
	COMPARE(12Uz);
	COMPARE(1e3);
	COMPARE(.5f);
	COMPARE(09e2);
	COMPARE(1.25e+1'0F);
	COMPARE(0x1p4);
	COMPARE(0x.8p-2f);
	COMPARE(0x1.abcdefp12L);
	COMPARE(0x1.0000'0000'0000'0002p+0L);
	COMPARE(1.000000000000000001L);
	COMPARE(-0.0L);
}

TEST_CASE("numeric promotions, conversions and precedence match compiler")
{
	COMPARE(+true);
	COMPARE(+'a');
	COMPARE('a' + true);
	COMPARE(- -'a');
	COMPARE(-1u / 2);
	COMPARE(0u - 1);
	COMPARE(0xffffffff + 2);
	COMPARE(0xffffffff + 2LL);
	COMPARE(-1L + 1u);
	COMPARE((-10 % 3) + (20 / -3));
	COMPARE(20 / 3 * 3 + 2 * (5 - 4));
	COMPARE((0, 7) + 1);
	COMPARE(16777216.0f + 1.0f);
	COMPARE(16777216.0f + 1.0);
	COMPARE((0x1p60L + 1.0L) - 0x1p60L);
	COMPARE(0x1p60 + 1.0L - 0x1p60L);
	INITIALIZER(unsigned char, {255});
	INITIALIZER(float, {6.4});
	INITIALIZER(float, {16'777'218});
	INITIALIZER(bool, {1});
	INITIALIZER(long double, {1.000000000000000001L});
}

TEST_CASE("invalid or undefined numeric inputs report ParseError")
{
	for (const char* source : {
		"0x", "0b2", "09", "1''2", "1e+", "0x1.4", "0x1pA", "1lL",
		"1.0ff", "18446744073709551616ULL", "1e99999L", "1 2", "1 / 0", "1.0 / 0.0",
		"1 % 0", "1.0 % 2", "2147483647 + 1", "50000 * 50000", "-2147483647 - 2",
		"-(-2147483647 - 1)", "- -(-2147483647 - 1)",
		"(-2147483647 - 1) / -1", "(-2147483647 - 1) % -1"
	})
	{
		INFO(source);
		CHECK_THROWS_AS(ezcfg::Interpreter(source, false).parseExpression(), ezcfg::ParseError);
	}
	unsigned char byte{};
	bool flag{};
	float real{};
	int integer{};
	CHECK_THROWS_AS(ezcfg::Interpreter("{256}", false).parse(byte), ezcfg::ParseError);
	CHECK_THROWS_AS(ezcfg::Interpreter("{-1}", false).parse(byte), ezcfg::ParseError);
	CHECK_THROWS_AS(ezcfg::Interpreter("{2}", false).parse(flag), ezcfg::ParseError);
	CHECK_THROWS_AS(ezcfg::Interpreter("{16777217}", false).parse(real), ezcfg::ParseError);
	CHECK_THROWS_AS(ezcfg::Interpreter("{1e100}", false).parse(real), ezcfg::ParseError);
	CHECK_THROWS_AS(ezcfg::Interpreter("{1.0}", false).parse(integer), ezcfg::ParseError);
	CHECK_THROWS_AS(ezcfg::Interpreter("1e100", false).parse(integer), ezcfg::ParseError);
}

TEST_CASE("numeric token boundaries are checked even when parsing successive values")
{
	for (const char* source : {"1e2.3", "0b10.11", "0xffu.5", "0xE+1", "1.0f'a'"})
	{
		INFO(source);
		double value = 42;
		CHECK_THROWS_AS(ezcfg::Interpreter(source, false).parse(value), ezcfg::ParseError);
		CHECK(value == 42);
	}

	ezcfg::Interpreter input("1e2 .3; 0xE + 1", false);
	double first{}, second{};
	int third{};
	input.parse(first, second, third);
	CHECK(first == 100);
	CHECK(second == .3);
	CHECK(third == 15);
	CHECK_FALSE(input);
}

TEST_CASE("floating literals round to zero on underflow without accepting overflow")
{
	compare("1.0e-50f", static_cast<float>(1.0e-50L));
	compare("-1.0e-50f", -static_cast<float>(1.0e-50L));
	compare("0x1p-150f", static_cast<float>(0x1p-150L));
	compare("0x1.01p-150f", static_cast<float>(0x1.01p-150L));
	compare(".00001e-99999", 0.0);
	compare("-1e-999999999999999999999999L", -0.0L);
	compare("-0x1p-99999L", -0.0L);
	compare("0x0p999999999999999999999999L", 0.0L);
	CHECK_THROWS_AS(ezcfg::Interpreter("0x1p99999L", false).parseExpression(), ezcfg::ParseError);
	CHECK_THROWS_AS(ezcfg::Interpreter("0x1p99999", false).parseExpression(), ezcfg::ParseError);
	CHECK_THROWS_AS(ezcfg::Interpreter(".01e999999999999999999999999f", false).parseExpression(), ezcfg::ParseError);
}

#undef INITIALIZER
#undef COMPARE
