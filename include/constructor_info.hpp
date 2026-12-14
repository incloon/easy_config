/***************************************\
|*  This file is part of easy_config.  *|
|*  Copyright (c) 2021-2026 Incloon    *|
|*  SPDX-License-Identifier: MIT       *|
\***************************************/
#pragma once

#include <container_info.hpp>

#include <cstddef>
#include <expected>
#include <functional>
#include <initializer_list>
#include <meta>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

namespace ezcfg::detail
{
	struct ConstructorInfo
	{
		std::meta::info candidate{};
		bool ambiguous = false;
		bool has_template = false;
	};

	template<class T>
	consteval ConstructorInfo constructorInfo()
	{
		using namespace std::meta;
		ConstructorInfo result;
		for (const auto member : members_of(^^T, access_context::unprivileged()))
		{
			if (is_template(member) && is_constructor_template(member))
			{
				if (!is_deleted(member)) result.has_template = true;
			}
			else if (is_constructor(member) && !is_deleted(member)
				&& !is_copy_constructor(member) && !is_move_constructor(member))
			{
				if (result.candidate != info{}) result.ambiguous = true;
				result.candidate = member;
			}
		}
		return result;
	}

	template<class... Args>
	struct ConstructorParameters {};

	struct ConstructorSignature
	{
		std::meta::info parameters;
		std::size_t required;
	};

	consteval ConstructorSignature constructorSignature(std::meta::info constructor)
	{
		auto parameters = std::meta::parameters_of(constructor);
		auto required = parameters.size();
		while (required != 0 && std::meta::has_default_argument(parameters[required - 1])) --required;
		for (auto& parameter : parameters) parameter = std::meta::type_of(parameter);
		return {std::meta::substitute(^^ConstructorParameters, parameters), required};
	}

	template<class T>
	inline constexpr bool is_initializer_list_v = false;

	template<class T>
	inline constexpr bool is_initializer_list_v<std::initializer_list<T>> = true;

	template<class T>
	inline constexpr bool is_borrowing_constructor_target_v = std::is_reference_v<T> || is_initializer_list_v<T>;

	// Inspect stored values, not comparators, allocators or constructor parameter types.
	template<class T>
		requires is_container_v<T>
	inline constexpr bool is_borrowing_constructor_target_v<T> =
		is_borrowing_constructor_target_v<std::remove_cv_t<typename T::value_type>>;

	template<template<class...> class C, class... Ts>
		requires is_one_of_v<C<Ts...>, std::pair, std::tuple, std::optional, std::variant, std::expected>
	inline constexpr bool is_borrowing_constructor_target_v<C<Ts...>> =
		(is_borrowing_constructor_target_v<std::remove_cv_t<Ts>> || ...);

	template<class T>
	inline constexpr bool is_borrowing_constructor_target_v<std::reference_wrapper<T>> = true;

	template<class T, std::size_t N>
	inline constexpr bool is_borrowing_constructor_target_v<std::span<T, N>> = true;

	template<class Char, class Traits>
	inline constexpr bool is_borrowing_constructor_target_v<std::basic_string_view<Char, Traits>> = true;

	template<class T>
	inline constexpr bool is_constructor_argument_v =
		std::is_object_v<std::remove_reference_t<T>> && !std::is_array_v<std::remove_reference_t<T>>
		&& (!std::is_lvalue_reference_v<T> || std::is_const_v<std::remove_reference_t<T>>)
		&& !is_initializer_list_v<std::decay_t<T>>;
}
