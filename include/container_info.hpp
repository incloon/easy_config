/***************************************\
|*  This file is part of easy_config.  *|
|*  Copyright (c) 2021-2026 Incloon    *|
|*  SPDX-License-Identifier: MIT       *|
\***************************************/
#pragma once

#include <array>
#include <deque>
#include <forward_list>
#include <list>
#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ezcfg::detail
{
	template<class T, template<class...> class C>
	inline constexpr bool is_specialization_v = false;

	template<template<class...> class C, class... Args>
	inline constexpr bool is_specialization_v<C<Args...>, C> = true;

	template<class T, template<class...> class... Cs>
	inline constexpr bool is_one_of_v = (is_specialization_v<T, Cs> || ...);

	template<class T>
	inline constexpr bool is_container_v = is_one_of_v<T, std::vector, std::deque, std::list, std::forward_list,
		std::set, std::multiset, std::unordered_set, std::unordered_multiset,
		std::map, std::multimap, std::unordered_map, std::unordered_multimap>;

	template<class T, std::size_t N>
	inline constexpr bool is_container_v<std::array<T, N>> = true;
}
