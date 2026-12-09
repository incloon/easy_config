/***************************************\
|*  This file is part of easy_config.  *|
|*  Copyright (c) 2021-2026 Incloon    *|
|*  SPDX-License-Identifier: MIT       *|
\***************************************/
#pragma once

#include <array>
#include <meta>
#include <string>
#include <string_view>
#include <type_traits>

namespace ezcfg::detail
{
	consteval void appendScope(std::string& name, std::meta::info scope)
	{
		if (!std::meta::is_namespace(scope) && !std::meta::is_type(scope)) return;
		if (std::meta::has_parent(scope)) appendScope(name, std::meta::parent_of(scope));
		if (std::meta::has_identifier(scope))
		{
			if (!name.empty()) name += "::";
			name += std::meta::identifier_of(scope);
		}
	}

	consteval auto enumScope(std::meta::info scope)
	{
		std::string name;
		appendScope(name, scope);
		return std::string_view(std::define_static_string(name), name.size());
	}

	template<class E>
	struct EnumEntry
	{
		std::string_view name;
		E value;
	};

	template<class E>
	consteval auto enumEntries()
	{
		constexpr auto count = std::meta::enumerators_of(^^E).size();
		std::array<EnumEntry<E>, count> entries{};
		const auto enumerators = std::meta::enumerators_of(^^E);
		for (std::size_t i = 0; i < count; ++i)
		{
			const auto name = std::meta::identifier_of(enumerators[i]);
			entries[i] = {std::string_view(std::define_static_string(name), name.size()),
				std::meta::extract<E>(enumerators[i])};
		}
		return entries;
	}

	template<class E>
	struct EnumInfo
	{
		static constexpr auto entries = enumEntries<E>();
		static constexpr auto scope = enumScope(^^E);
		static constexpr auto enclosing = std::meta::has_parent(^^E)
			? enumScope(std::meta::parent_of(^^E)) : std::string_view{};

		static bool acceptsQualifier(std::string_view supplied, bool absolute)
		{
			if (supplied.empty() && !absolute) return !std::is_scoped_enum_v<E>;
			if (matchesScope(scope, supplied, absolute)) return true;
			if constexpr (!std::is_scoped_enum_v<E>)
				return matchesScope(enclosing, supplied, absolute);
			return false;
		}

	private:
		static bool matchesScope(std::string_view expected, std::string_view supplied, bool absolute)
		{
			if (expected == supplied) return true;
			return !absolute && expected.size() > supplied.size() + 2 && expected.ends_with(supplied)
				&& expected.substr(expected.size() - supplied.size() - 2, 2) == "::";
		}
	};
}
