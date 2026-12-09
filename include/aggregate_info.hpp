/***************************************\
|*  This file is part of easy_config.  *|
|*  Copyright (c) 2021-2026 Incloon    *|
|*  SPDX-License-Identifier: MIT       *|
\***************************************/
#pragma once

#include <array>
#include <meta>
#include <string_view>

namespace ezcfg::detail
{
	template<class T>
	consteval auto aggregateMembers()
	{
		constexpr auto access = std::meta::access_context::unprivileged();
		static_assert(std::meta::bases_of(^^T, access).empty(),
			"ezcfg: aggregate base classes are not supported");
		constexpr auto count = std::meta::nonstatic_data_members_of(^^T, access).size();
		const auto members = std::meta::nonstatic_data_members_of(^^T, access);
		std::array<std::meta::info, count> result{};
		for (std::size_t i = 0; i < count; ++i) result[i] = members[i];
		return result;
	}

	consteval auto memberName(std::meta::info member)
	{
		const auto name = std::meta::identifier_of(member);
		return std::string_view(std::define_static_string(name), name.size());
	}
}
