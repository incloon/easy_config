/***************************************\
|*  This file is part of easy_config.  *|
|*  Copyright (c) 2021-2026 Incloon    *|
|*  SPDX-License-Identifier: MIT       *|
\***************************************/
#pragma once

#include <aggregate_info.hpp>
#include <container_info.hpp>
#include <enum_info.hpp>

#include <charconv>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace ezcfg
{
	namespace detail
	{
		// Check the original types before overload resolution can convert a leaf to bool or string.
		template<class T, class... Parents>
		consteval bool canSerialize()
		{
			using U = std::remove_cvref_t<T>;
			if constexpr (std::is_arithmetic_v<U> || std::is_enum_v<U> || std::is_same_v<U, std::string>)
				return true;
			else if constexpr (std::is_array_v<U>)
				return canSerialize<std::remove_extent_t<U>, Parents...>();
			else if constexpr (is_container_v<U>)
				return canSerialize<typename U::value_type, Parents...>();
			else if constexpr (is_specialization_v<U, std::pair>)
				return canSerialize<typename U::first_type, Parents...>() && canSerialize<typename U::second_type, Parents...>();
			else if constexpr (std::is_class_v<U> && std::is_aggregate_v<U>)
			{
				// A tree can contain a vector of its own type.
				if constexpr (!(std::is_same_v<U, Parents> || ...))
				{
					template for (constexpr auto member : aggregateMembers<U>())
					{
						using Member = [:std::meta::type_of(member):];
						if constexpr (!canSerialize<Member, Parents..., U>()) return false;
					}
				}
				return true;
			}
			else
				return false;
		}

		class CppWriter
		{
		public:
			template<class T>
			std::string operator()(const T& value) &&
			{
				write(value);
				return std::move(output);
			}

		private:
			void quote(std::string_view text, char delimiter)
			{
				output += delimiter;
				for (unsigned char ch : text)
				{
					if (ch == static_cast<unsigned char>(delimiter) || ch == '\\')
					{
						output += '\\';
						output += static_cast<char>(ch);
					}
					else if (ch == '\n') output += "\\n";
					else if (ch == '\r') output += "\\r";
					else if (ch == '\t') output += "\\t";
					else if (ch >= 32 && ch <= 126) output += static_cast<char>(ch);
					else
					{
						output += '\\';
						output += static_cast<char>('0' + (ch >> 6));
						output += static_cast<char>('0' + ((ch >> 3) & 7));
						output += static_cast<char>('0' + (ch & 7));
					}
				}
				output += delimiter;
			}

			void write(const std::string& value) { quote(value, '"'); }
			void write(char value) { quote(std::string_view(&value, 1), '\''); }
			void write(bool value) { output += value ? "true" : "false"; }

			template<class T>
			void writeNumber(T value)
			{
				char buffer[128];
				const auto [end, error] = std::to_chars(buffer, buffer + sizeof(buffer), value);
				if (error != std::errc{}) throw std::domain_error("ezcfg: cannot format number");
				const std::string_view text(buffer, end);
				output += text;
				if constexpr (std::is_floating_point_v<T>)
					if (text.find_first_of(".eE") == text.npos) output += ".0";
				if constexpr (std::is_unsigned_v<T>) output += 'u';
				if constexpr (std::is_same_v<T, long> || std::is_same_v<T, unsigned long> ||
					std::is_same_v<T, long double>) output += 'L';
				if constexpr (std::is_same_v<T, long long> || std::is_same_v<T, unsigned long long>) output += "LL";
				if constexpr (std::is_same_v<T, float>) output += 'f';
			}

			template<class T>
				requires std::is_arithmetic_v<T>
			void write(T value)
			{
				using Promoted = decltype(+value);
				if constexpr (std::is_floating_point_v<T>)
				{
					if (!std::isfinite(value)) throw std::domain_error("ezcfg: non-finite float has no supported literal");
				}
				else if constexpr (std::is_signed_v<Promoted>)
				{
					if (+value == std::numeric_limits<Promoted>::min())
					{
						// The positive magnitude of the minimum cannot be a literal of this type.
						output += "(-";
						writeNumber(std::numeric_limits<Promoted>::max());
						output += " - 1)";
						return;
					}
				}
				writeNumber(+value);
			}

			template<class E>
				requires std::is_enum_v<E>
			void write(E value)
			{
				using Info = EnumInfo<E>;
				for (const auto& entry : Info::entries)
				{
					if (entry.value != value) continue;
					if (!Info::scope.empty())
					{
						output += Info::scope;
						output += "::";
					}
					output += entry.name;
					return;
				}
				throw std::domain_error("ezcfg: enum value has no named enumerator");
			}

			template<class Range>
				requires (std::is_array_v<Range> || is_container_v<Range>)
			void write(const Range& values)
			{
				output += '{';
				bool first = true;
				for (const auto& value : values)
				{
					if (!std::exchange(first, false)) output += ", ";
					write(value);
				}
				output += '}';
			}

			template<class A, class B>
			void write(const std::pair<A, B>& value)
			{
				output += '{';
				write(value.first);
				output += ", ";
				write(value.second);
				output += '}';
			}

			template<class T>
				requires (std::is_class_v<T> && std::is_aggregate_v<T> && !is_container_v<T>)
			void write(const T& value)
			{
				static constexpr auto members = aggregateMembers<T>();
				output += '{';
				bool first = true;
				template for (constexpr auto member : members)
				{
					constexpr auto name = memberName(member);
					if (!std::exchange(first, false)) output += ", ";
					output += '.';
					output += name;
					output += " = ";
					write(value.[:member:]);
				}
				output += '}';
			}

			std::string output;
		};
	}

	template<class T>
		requires (detail::canSerialize<T>())
	std::string serialize(const T& value)
	{
		return detail::CppWriter{}(value);
	}
}
