/***************************************\
|*  This file is part of easy_config.  *|
|*  Copyright (c) 2021-2026 Incloon    *|
|*  SPDX-License-Identifier: MIT       *|
\***************************************/
#pragma once

#include <aggregate_info.hpp>
#include <enum_info.hpp>

#include <charconv>
#include <cmath>
#include <deque>
#include <forward_list>
#include <limits>
#include <list>
#include <map>
#include <set>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace ezcfg
{
	namespace detail
	{
		template<template<class...> class Container>
		struct ContainerTag {};

		template<template<class...> class C, template<class...> class... Ts>
		inline constexpr bool oneOfContainers = (std::is_same_v<ContainerTag<C>, ContainerTag<Ts>> || ...);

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
			void writeRange(const Range& values)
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

			template<class T, std::size_t N>
			void write(const T (&values)[N]) { writeRange(values); }

			template<class T, std::size_t N>
			void write(const std::array<T, N>& values) { writeRange(values); }

			template<template<class...> class C, class... Ts>
				requires oneOfContainers<C, std::vector, std::deque, std::list, std::forward_list,
					std::set, std::multiset, std::unordered_set, std::unordered_multiset,
					std::map, std::multimap, std::unordered_map, std::unordered_multimap>
			void write(const C<Ts...>& values) { writeRange(values); }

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
				requires (std::is_class_v<T> && std::is_aggregate_v<T>)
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
	std::string serialize(const T& value)
	{
		return detail::CppWriter{}(value);
	}
}
