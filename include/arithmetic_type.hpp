/***************************************\
|*  This file is part of easy_config.  *|
|*  Copyright (c) 2021-2026 Incloon    *|
|*  SPDX-License-Identifier: MIT       *|
\***************************************/
#pragma once

#include <bit>
#include <cmath>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <variant>

namespace ezcfg
{
	class ArithmeticT
	{
		using Storage = std::variant<bool, char, int, unsigned int, long, unsigned long,
			long long, unsigned long long, float, double, long double>;
		enum class Operation { add, sub, mul, div, rem };

	public:
		template<class T>
			requires std::is_constructible_v<Storage, T>
		ArithmeticT(T value) : value(value) {}

		template<class Fn>
		decltype(auto) visit(Fn&& fn) const
		{ return std::visit(std::forward<Fn>(fn), value); }

		template<class T>
			requires std::is_arithmetic_v<T>
		operator T() const
		{ return convert<T>(); }

		template<class T>
		T convert(bool list_init = false) const
		{
			return visit([list_init](auto from) -> T {
				using From = decltype(from);
				if constexpr (std::is_integral_v<From> && std::is_integral_v<T>)
				{
					if (list_init && !fits_integer<T>(from))
						throw std::domain_error("Narrowing integer conversion");
				}
				else if constexpr (std::is_integral_v<T>)
				{
					if (list_init)
						throw std::domain_error("Narrowing floating-point to integer conversion");
					if constexpr (!std::is_same_v<T, bool>)
					{
						const auto limit = std::ldexp(1.0L, std::numeric_limits<T>::digits);
						const auto truncated = std::trunc(static_cast<long double>(from));
						const auto lower = std::is_signed_v<T> ? -limit : 0;
						if (!(truncated >= lower && truncated < limit))
							throw std::domain_error("Floating-point value out of integer range");
					}
				}
				else if constexpr (std::is_integral_v<From>)
				{
					if (list_init)
					{
						auto magnitude = static_cast<unsigned long long>(from);
						if constexpr (std::is_signed_v<From>)
							if (from < 0) magnitude = 0ULL - magnitude;
						if (std::bit_width(magnitude) - std::countr_zero(magnitude) >
							std::numeric_limits<T>::digits && magnitude != 0)
							throw std::domain_error("Narrowing integer to floating-point conversion");
					}
				}
				const auto result = static_cast<T>(from);
				if constexpr (std::is_floating_point_v<From> && std::is_floating_point_v<T>)
					if (std::isfinite(from) && !std::isfinite(result))
						throw std::domain_error("Floating-point conversion overflow");
				return result;
			});
		}

		ArithmeticT operator+() const
		{ return visit([](auto x) -> ArithmeticT { return +x; }); }

		ArithmeticT operator-() const
		{
			return visit([](auto x) -> ArithmeticT {
				using T = decltype(+x);
				if constexpr (std::is_integral_v<T> && std::is_signed_v<T>)
					if (+x == std::numeric_limits<T>::min())
						throw std::domain_error("Signed integer negation overflow");
				return -x;
			});
		}

		ArithmeticT operator+(const ArithmeticT& rhs) const { return binary(Operation::add, rhs); }
		ArithmeticT operator-(const ArithmeticT& rhs) const { return binary(Operation::sub, rhs); }
		ArithmeticT operator*(const ArithmeticT& rhs) const { return binary(Operation::mul, rhs); }
		ArithmeticT operator/(const ArithmeticT& rhs) const { return binary(Operation::div, rhs); }
		ArithmeticT operator%(const ArithmeticT& rhs) const { return binary(Operation::rem, rhs); }

		friend std::ostream& operator<<(std::ostream& out, const ArithmeticT& value)
		{
			return value.visit([&](auto x) -> std::ostream& {
				if constexpr (std::is_same_v<decltype(x), char>) return out << +x;
				else return out << x;
			});
		}

	private:
		template<class To, class From>
		static bool fits_integer(From from)
		{
			if constexpr (std::is_signed_v<From>)
				if (from < 0)
				{
					if constexpr (std::is_signed_v<To>) return from >= std::numeric_limits<To>::min();
					else return false;
				}
			return static_cast<unsigned long long>(from) <= std::numeric_limits<To>::max();
		}

		ArithmeticT binary(Operation op, const ArithmeticT& rhs) const
		{
			return std::visit([op](auto a, auto b) {
				using T = decltype(a + b);
				return calculate(op, static_cast<T>(a), static_cast<T>(b));
			}, value, rhs.value);
		}

		template<class T>
		static ArithmeticT calculate(Operation op, T a, T b)
		{
			if (op == Operation::div || op == Operation::rem)
			{
				if (b == 0) throw std::domain_error("Division or remainder by zero");
				if constexpr (std::is_integral_v<T> && std::is_signed_v<T>)
					if (a == std::numeric_limits<T>::min() && b == -1)
						throw std::domain_error("Signed integer division overflow");
			}
			if constexpr (std::is_integral_v<T> && std::is_signed_v<T>)
			{
				T result;
				if (op == Operation::add && !__builtin_add_overflow(a, b, &result)) return result;
				if (op == Operation::sub && !__builtin_sub_overflow(a, b, &result)) return result;
				if (op == Operation::mul && !__builtin_mul_overflow(a, b, &result)) return result;
				if (op == Operation::div) return a / b;
				if (op == Operation::rem) return a % b;
				throw std::domain_error("Signed integer arithmetic overflow");
			}
			else
			{
				T result;
				switch (op)
				{
				case Operation::add: result = a + b; break;
				case Operation::sub: result = a - b; break;
				case Operation::mul: result = a * b; break;
				case Operation::div: result = a / b; break;
				case Operation::rem:
					if constexpr (std::is_integral_v<T>) return a % b;
					else throw std::domain_error("Remainder requires integer operands");
				}
				if constexpr (std::is_floating_point_v<T>)
					if (!std::isfinite(result)) throw std::domain_error("Floating-point arithmetic overflow");
				return result;
			}
		}

		Storage value;
	};
} /* namespace: ezcfg */
