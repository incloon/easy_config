/***************************************\
|*  This file is part of easy_config.  *|
|*  Copyright (c) 2021-2026 Incloon    *|
|*  SPDX-License-Identifier: MIT       *|
\***************************************/
#pragma once

#include <type_traits>
#include <algorithm>
#include <concepts>
#include <utility>
#include <lexer.hpp>
#include <aggregate_info.hpp>
#include <constructor_info.hpp>
#include <enum_info.hpp>

#include <string>
#include <array>
#include <vector>
#include <deque>
#include <list>
#include <forward_list>
#include <set>
#include <map>
#include <unordered_set>
#include <unordered_map>

namespace ezcfg
{
	template<class>
	inline constexpr bool always_false_v = false;

	class Interpreter
	{
	public:
		Interpreter() = default;

		Interpreter(const std::string& str, bool is_file = true)
			: lex{ str, is_file }
		{}

		bool loadFile(const std::string& file)
		{ return lex.loadFile(file); }

		bool loadSource(const std::string& source)
		{ return lex.loadSource(source); }

		template<typename T>
			requires std::is_arithmetic_v<T>
		void parse(T& data)
		{
			parseArithmeticCell(data, true);
			lex.option(Token::SEMICOLON);
		}

		template<class T>
			requires (!std::is_arithmetic_v<T>)
		void parse(T& data)
		{
			if constexpr (std::is_class_v<T> && !usesOrdinaryDispatch<T>())
				parseConstructedClass(data, true);
			else
			{
				parserDispatcher(data);
				lex.option(Token::SEMICOLON);
			}
		}

		template<typename T, typename... TS>
		inline void parse(T& data, TS&... data_pkg)
		{
			parse(data);
			parse(data_pkg...);
		}

		template<class T>
			requires (std::is_class_v<T> && !std::is_aggregate_v<T>)
		T construct()
		{
			beginConstructor<T>();
			return constructAutomatic<T>(true);
		}

		template<class T, class... Args>
			requires (std::is_class_v<T> && !std::is_aggregate_v<T>)
		T constructWith()
		{
			beginConstructor<T>();
			return readConstructorArguments<T, sizeof...(Args)>(detail::ConstructorParameters<Args...>{}, true);
		}

		inline ArithmeticT parseExpression()
		{
			return numeric([&] {
				auto result = exprList();
				if (!lex.option(Token::SEMICOLON) && lex.getToken() != Token::END)
					lex.syntaxError("Expected end of expression or ';'");
				return result;
			});
		}

		explicit operator bool() const
		{ return static_cast<bool>(lex); }

	private:
		struct NonOrdinaryDispatch {};

		template<class T>
		static consteval bool usesOrdinaryDispatch()
		{
			return requires (Interpreter& parser, T& value) {
				{ parser.parserDispatcher(value) } -> std::same_as<void>;
			};
		}

		void rejectDesignatedConstructorInitializer()
		{
			if (lex.getToken() == Token::DOT)
				lex.syntaxError("Designated initializers require an aggregate class");
		}

		template<class T>
		void beginConstructor()
		{
			lex.match(Token::L_BRACE);
			rejectDesignatedConstructorInitializer();
			if constexpr (detail::is_borrowing_constructor_target_v<std::remove_cv_t<T>>)
				lex.syntaxError("Cannot construct a borrowing type from temporary parser arguments");
		}

		template<class T>
		void parseConstructedClass(T& data, bool top_level)
		{
			beginConstructor<T>();
			if constexpr (!std::is_abstract_v<T> && std::is_destructible_v<T> && std::is_assignable_v<T&, T>)
				data = constructAutomatic<T>(top_level);
			else
				lex.syntaxError("Cannot assign a constructed value; use construct<T>() or constructWith<T, Args...>()");
		}

		template<class T>
		T constructAutomatic(bool top_level)
		{
			static constexpr auto info = detail::constructorInfo<T>();
			if constexpr (info.ambiguous || (info.has_template && info.candidate != std::meta::info{}))
				lex.syntaxError("Multiple constructors; specify argument types with constructWith<T, Args...>()");
			else if constexpr (info.has_template)
				lex.syntaxError("Cannot infer constructor template arguments; use constructWith<T, Args...>()");
			else if constexpr (info.candidate == std::meta::info{})
				lex.syntaxError("No accessible, non-deleted constructor");
			else if constexpr (std::meta::is_vararg_function(info.candidate))
				lex.syntaxError("Cannot infer variadic constructor arguments; use constructWith<T, Args...>()");
			else
			{
				constexpr auto signature = detail::constructorSignature(info.candidate);
				using Parameters = [:signature.parameters:];
				return readConstructorArguments<T, signature.required>(Parameters{}, top_level);
			}
		}

		template<class Arg>
		static decltype(auto) forwardConstructorArgument(std::decay_t<Arg>& value)
		{
			if constexpr (std::is_reference_v<Arg>)
				return static_cast<Arg>(value);
			else if constexpr (std::is_move_constructible_v<std::decay_t<Arg>>)
				return std::move(value);
			else
				return std::as_const(value);
		}

		// An overload can accept T& even when its nested storage cannot be parsed.
		template<class T, class... Parents>
		static consteval bool supportsConstructorStorage()
		{
			if constexpr ((std::is_same_v<T, Parents> || ...))
				return true;
			else if constexpr (!requires { sizeof(T); } || std::is_const_v<T> || std::is_volatile_v<T>
				|| std::is_reference_v<T> || detail::is_initializer_list_v<T>)
				return false;
			else if constexpr (!usesOrdinaryDispatch<T>())
				return std::is_class_v<T> && !std::is_aggregate_v<T>;
			else if constexpr (std::is_array_v<T>)
				return supportsConstructorStorage<std::remove_extent_t<T>, Parents..., T>();
			else if constexpr (std::is_class_v<T> && std::is_aggregate_v<T>)
			{
				constexpr auto access = std::meta::access_context::unprivileged();
				if constexpr (!std::meta::bases_of(^^T, access).empty())
					return false;
				else
				{
					template for (constexpr auto member : detail::aggregateMembers<T>())
					{
						using Member = [:std::meta::type_of(member):];
						if (std::meta::is_bit_field(member) || !supportsConstructorStorage<Member, Parents..., T>())
							return false;
					}
				}
				return true;
			}
			else if constexpr (requires { typename T::mapped_type; })
			{
				using Entry = std::pair<typename T::key_type, typename T::mapped_type>;
				return std::is_default_constructible_v<Entry>
					&& std::is_constructible_v<typename T::value_type, Entry&&>
					&& supportsConstructorStorage<Entry, Parents..., T>();
			}
			else if constexpr (requires { typename T::first_type; typename T::second_type; })
			{
				using First = std::decay_t<typename T::first_type>;
				using Second = std::decay_t<typename T::second_type>;
				return !std::is_reference_v<typename T::first_type> && !std::is_reference_v<typename T::second_type>
					&& std::is_assignable_v<T&, T> && std::is_constructible_v<T, First&&, Second&&>
					&& std::is_default_constructible_v<First> && std::is_default_constructible_v<Second>
					&& supportsConstructorStorage<First, Parents..., T>()
					&& supportsConstructorStorage<Second, Parents..., T>();
			}
			else if constexpr (requires { typename T::value_type; } && !std::is_same_v<T, std::string>)
			{
				using Element = typename T::value_type;
				return std::is_default_constructible_v<Element> && std::is_constructible_v<Element, Element&&>
					&& supportsConstructorStorage<Element, Parents..., T>();
			}
			else
				return true;
		}

		template<class T, size_t Required, class... Args, class... Parsed>
		T readConstructorArguments(detail::ConstructorParameters<Args...> parameters, bool top_level, Parsed&&... parsed)
		{
			if (lex.getToken() == Token::R_BRACE)
			{
				if constexpr (sizeof...(Parsed) < Required)
					lex.syntaxError("Too few constructor arguments");
				else if constexpr (requires { T{std::forward<Parsed>(parsed)...}; })
				{
					lex.next();
					if (top_level) lex.option(Token::SEMICOLON);
					return T{std::forward<Parsed>(parsed)...};
				}
				else
					lex.syntaxError("Cannot call a constructor with these arguments; check the types for constructWith<T, Args...>()");
			}

			rejectDesignatedConstructorInitializer();
			if constexpr (sizeof...(Args) == 0)
				lex.syntaxError("Too many constructor arguments");
			else
				return readConstructorArgument<T, Required>(parameters, top_level, std::forward<Parsed>(parsed)...);
		}

		template<class T, size_t Required, class Arg, class... Rest, class... Parsed>
		T readConstructorArgument(detail::ConstructorParameters<Arg, Rest...>, bool top_level, Parsed&&... parsed)
		{
			using Storage = std::decay_t<Arg>;
			if constexpr (detail::is_constructor_argument_v<Arg> && supportsConstructorStorage<Storage>())
			{
				const auto readRest = [&](auto& value) -> T {
					if (lex.getToken() != Token::R_BRACE) lex.match(Token::COMMA);
					return readConstructorArguments<T, Required>(detail::ConstructorParameters<Rest...>{}, top_level,
						std::forward<Parsed>(parsed)..., forwardConstructorArgument<Arg>(value));
				};
				if constexpr (usesOrdinaryDispatch<Storage>())
				{
					if constexpr (requires { Storage{}; })
					{
						Storage value{};
						parserDispatcher(value);
						return readRest(value);
					}
				}
				else if constexpr (!std::is_abstract_v<Storage> && std::is_destructible_v<Storage>)
				{
					beginConstructor<Storage>();
					auto value = constructAutomatic<Storage>(false);
					return readRest(value);
				}
			}
			lex.syntaxError("Cannot parse this constructor parameter; specify supported types with constructWith<T, Args...>()");
		}

		/*
		<list>    =   <expr> {"," <expr>}
		<expr>    =   <term> {("+" | "-") <term>}
		<term>    =   <factor> {("*" | "/" | "%") <factor>}
		<factor>  =   ("+" | "-") <factor> | <base>
		<base>    =   <constant> | "(" <list> ")"
		*/

		template<class Fn>
		auto numeric(Fn&& fn) -> decltype(fn())
		{
			const auto line = lex.getLineNum();
			const auto column = lex.getColumnNum();
			try
			{
				return fn();
			}
			catch (const std::domain_error& error)
			{
				throw ParseError(lex.currentFilename(), line, column, error.what());
			}
		}

		ArithmeticT exprList()
		{
			auto&& op = exprExpr();
			while (lex.option(Token::COMMA))
				op = exprExpr();
			return op;
		}

		ArithmeticT exprExpr()
		{
			auto&& l_op = exprTerm();
			while(true)
				switch (lex.getToken())
				{
				case Token::ADD:
					lex.next();
					l_op = l_op + exprTerm();
					break;
				case Token::SUB:
					lex.next();
					l_op = l_op - exprTerm();
					break;
				default:
					return l_op;
				}
		}

		ArithmeticT exprTerm()
		{
			auto&& l_op = exprFactor();
			while (true)
				switch (lex.getToken())
				{
				case Token::MUL:
					lex.next();
					l_op = l_op * exprFactor();
					break;
				case Token::DIV:
					lex.next();
					l_op = l_op / exprFactor();
					break;
				case Token::REM:
					lex.next();
					l_op = l_op % exprFactor();
					break;
				default:
					return l_op;
				}
		}

		ArithmeticT exprFactor()
		{
			if (lex.option(Token::ADD)) return +exprFactor();
			if (lex.option(Token::SUB)) return -exprFactor();
			return exprBase();
		}

		ArithmeticT exprBase()
		{
			if (lex.option(Token::L_PARENTHESIS))
			{
				auto&& temp = exprList();
				lex.match(Token::R_PARENTHESIS);
				return temp;
			}
			else
				return exprConst();
		}

		ArithmeticT exprConst()
		{
			if (lex.getToken() == Token::INT || lex.getToken() == Token::FLOAT)
			{
				auto&& temp = lex.getNumber();
				lex.next();
				return temp;
			}
			else
				lex.syntaxError("Expected number");
		}

		template<typename T>
		void parseArithmeticCell(T& num, bool top_level = false)
		{
			num = numeric([&]() -> T {
				if (lex.option(Token::L_BRACE))
				{
					if (lex.option(Token::R_BRACE)) return T{};
					const auto result = exprExpr().template convert<T>(true);
					lex.option(Token::COMMA);
					lex.match(Token::R_BRACE);
					return result;
				}
				return top_level ? exprList().template convert<T>()
					: exprExpr().template convert<T>(true);
			});
		}

		void stringToString(std::string& string)
		{
			string = lex.getTokenText();
			lex.match(Token::STR);
		}

		template<typename T, size_t n>
		void stringToString(T(&string)[n])
		{
			const std::string& raw = lex.getTokenText();

			if (raw.size() >= n)
				lex.syntaxError("initializer-string for current array is too long");

			for (size_t i = 0; i < raw.size(); ++i)
				string[i] = raw[i];
			for (size_t i = raw.size(); i < n; ++i)
				string[i] = 0;

			lex.match(Token::STR);
		}

		void characterStreamToString(std::string& string)
		{
			char temp;
			parseArithmeticCell(temp);
			string.clear();
			string.push_back(temp);
			while (lex.getToken() == Token::COMMA)
			{
				if (lex.next() == Token::R_BRACE)
					return ;
				parseArithmeticCell(temp);
				string.push_back(temp);
			}
		}

		template<typename T, size_t n>
		void characterStreamToString(T(&string)[n])
		{
			size_t i = 0;
			parseArithmeticCell(string[i++]);
			while (lex.getToken() == Token::COMMA)
			{
				if (lex.next() == Token::R_BRACE)
					break;
				if (i >= n)
					lex.syntaxError("too many array elements");
				parseArithmeticCell(string[i++]);
			}
			for (; i < n; ++i)
				string[i] = 0;
		}

		template<typename T>
		void parseString(T& string)
		{
			if (lex.option(Token::L_BRACE))
			{
				if (lex.getToken() == Token::STR)
				{
					stringToString(string);
					lex.option(Token::COMMA);
				}
				else if (lex.getToken() != Token::R_BRACE)
					characterStreamToString(string);
				else if constexpr (std::is_array_v<std::remove_cvref_t<T>>)
				{
					using A = std::remove_cvref_t<T>;
					for (size_t i = 0; i < std::extent_v<A>; ++i)
						string[i] = 0;
				}
				else
					string.clear();
				lex.match(Token::R_BRACE);
			}
			else if (lex.getToken() == Token::STR)
				stringToString(string);
			else
				lex.syntaxError("Expected string");
		}

		template<size_t n, typename T>
		void parseArray(T& array)
		{
			lex.match(Token::L_BRACE);
			if constexpr (n != 0)
			{
				size_t i = 0;
				while (lex.getToken() != Token::R_BRACE)
				{
					if (i == n) lex.syntaxError("Too many array elements");
					parserDispatcher(array[i++]);
					if (!lex.option(Token::COMMA)) break;
				}
				for (; i < n; ++i) value_init(array[i]);
			}
			lex.match(Token::R_BRACE);
		}

		template<typename CellT, typename T>
		void parseDynamicArray(T& dynamic_array)
		{
			lex.match(Token::L_BRACE);
			typename std::decay<CellT>::type temp;
			dynamic_array.clear();
			if (lex.getToken() != Token::R_BRACE)
			{
				parserDispatcher(temp);
				dynamic_array.push_back(std::move(temp));
				while (lex.getToken() == Token::COMMA)
				{
					if (lex.next() == Token::R_BRACE)
						break;
					parserDispatcher(temp);
					dynamic_array.push_back(std::move(temp));
				}
			}
			lex.match(Token::R_BRACE);
		}

        template<typename CellT, typename T>
        void parseForwardList(T& forward_list)
        {
            lex.match(Token::L_BRACE);
            typename std::decay<CellT>::type temp;
            forward_list.clear();
            if (lex.getToken() != Token::R_BRACE)
            {
                parserDispatcher(temp);
                auto it = forward_list.insert_after(forward_list.before_begin(), std::move(temp));
                while (lex.getToken() == Token::COMMA)
                {
                    if (lex.next() == Token::R_BRACE)
                        break;
                    parserDispatcher(temp);
                    it = forward_list.insert_after(it, std::move(temp));
                }
            }
            lex.match(Token::R_BRACE);
        }

        template<typename CellT, typename T>
		void parseSet(T& set)
		{
			lex.match(Token::L_BRACE);
			typename std::decay<CellT>::type temp;
			set.clear();
			if (lex.getToken() != Token::R_BRACE)
			{
				parserDispatcher(temp);
				set.emplace(std::move(temp));
				while (lex.getToken() == Token::COMMA)
				{
					if (lex.next() == Token::R_BRACE)
						break;
					parserDispatcher(temp);
					set.emplace(std::move(temp));
				}
			}
			lex.match(Token::R_BRACE);
		}

		template<typename CellT1, typename CellT2, typename T>
		void parseMap(T& map)
		{
			lex.match(Token::L_BRACE);
			std::pair<CellT1, CellT2> pair;
			map.clear();
			if (lex.getToken() == Token::L_BRACE)
			{
				parserDispatcher(pair);
				map.emplace(std::move(pair));
				while (lex.getToken() == Token::COMMA)
				{
					if (lex.next() != Token::L_BRACE)
						break;
					parserDispatcher(pair);
					map.emplace(std::move(pair));
				}
			}
			lex.match(Token::R_BRACE);
		}


		template <class U>
		void value_init(U& x)
		{
			if constexpr (std::is_array_v<U>)
			{
				for (auto& e : x)
					value_init(e);
			}
			else if constexpr (requires { x = U{}; })
				x = U{};
			else
				lex.syntaxError("Cannot value-initialize an omitted element of this type");
		}

		template <std::meta::info Member, class T>
		void omit_member(T& data)
		{
			if constexpr (!std::meta::has_default_member_initializer(Member))
				value_init(data.[:Member:]);
		}

		template<std::size_t N>
		std::size_t readDesignator(const std::array<std::string_view, N>& names, std::size_t first)
		{
			if (lex.getToken() != Token::ID)
				lex.syntaxError("Expected member name after '.'");
			const auto match = std::find(names.begin() + first, names.end(), lex.getTokenText());
			if (match == names.end())
				lex.syntaxError("Unknown, duplicate or out-of-order member");
			lex.next();
			if (lex.getToken() != Token::L_BRACE)
				lex.match(Token::EQU);
			if (lex.getToken() == Token::R_BRACE || lex.getToken() == Token::END ||
				lex.getToken() == Token::COMMA)
				lex.syntaxError("Expected member initializer");
			return static_cast<std::size_t>(match - names.begin());
		}

		template <class T>
			requires (std::is_class_v<T> && std::is_aggregate_v<T>)
		void parserDispatcher(T& data)
		{
			static constexpr auto members = detail::aggregateMembers<T>();

			static constexpr auto names = [] {
				std::array<std::string_view, members.size()> result{};
				std::size_t i = 0;
				template for (constexpr auto member : members)
				{
					constexpr auto name = detail::memberName(member);
					result[i++] = name;
				}
				return result;
			}();

			lex.match(Token::L_BRACE);
			const bool designated = lex.option(Token::DOT);
			std::size_t next = designated ? readDesignator(names, 0) : 0;
			std::size_t i = 0;
			template for (constexpr auto member : members)
			{
				if (lex.getToken() == Token::R_BRACE || (designated && i != next))
					omit_member<member>(data);
				else
				{
					parserDispatcher(data.[:member:]);
					if (lex.getToken() != Token::R_BRACE)
					{
						lex.match(Token::COMMA);
						if (designated && lex.getToken() != Token::R_BRACE)
						{
							lex.match(Token::DOT);
							next = readDesignator(names, i + 1);
						}
					}
				}
				++i;
			}
			lex.match(Token::R_BRACE);
		}

		template<typename T>
			requires std::is_arithmetic_v<T>
		void parserDispatcher(T& num)
		{ parseArithmeticCell(num); }

		template<class E>
			requires std::is_enum_v<E>
		void parserDispatcher(E& data)
		{
			const bool braced = lex.option(Token::L_BRACE);
			if (braced && lex.option(Token::R_BRACE))
			{
				data = E{};
				return;
			}

			const bool absolute = lex.option(Token::SCOPE);
			std::string spelling;
			while (true)
			{
				if (lex.getToken() != Token::ID) lex.syntaxError("Expected enumerator name");
				spelling += lex.getTokenText();
				lex.next();
				if (!lex.option(Token::SCOPE)) break;
				spelling += "::";
			}

			const std::string_view full = spelling;
			const auto separator = full.rfind("::");
			const auto qualifier = separator == full.npos ? std::string_view{} : full.substr(0, separator);
			const auto name = separator == full.npos ? full : full.substr(separator + 2);
			using Info = detail::EnumInfo<E>;
			if (Info::acceptsQualifier(qualifier, absolute))
			{
				for (const auto& entry : Info::entries)
				{
					if (entry.name != name) continue;
					if (braced)
					{
						lex.option(Token::COMMA);
						lex.match(Token::R_BRACE);
					}
					data = entry.value;
					return;
				}
			}
			lex.syntaxError("Unknown enumerator for destination type: " + spelling);
		}



		template<typename T, size_t n>
		void parserDispatcher(T(&array)[n])
		{ parseArray<n>(array); }

		template<typename T1, size_t n>
		void parserDispatcher(std::array<T1, n>& array)
		{ parseArray<n>(array); }



		template<size_t n>
		void parserDispatcher(char(&string)[n])
		{ parseString(string); }

		template<size_t n>
		void parserDispatcher(signed char(&string)[n])
		{ parseString(string); }

		template<size_t n>
		void parserDispatcher(unsigned char(&string)[n])
		{ parseString(string); }

		void parserDispatcher(std::string& string)
		{ parseString(string); }



		template<typename T, typename A>
		void parserDispatcher(std::vector<T, A>& vector)
		{ parseDynamicArray<T>(vector); }

		template<typename T, typename A>
		void parserDispatcher(std::deque<T, A>& deque)
		{ parseDynamicArray<T>(deque); }

		template<typename T, typename A>
		void parserDispatcher(std::list<T, A>& list)
		{ parseDynamicArray<T>(list); }

		template<typename T, typename A>
		void parserDispatcher(std::forward_list<T, A>& forward_list)
		{ parseForwardList<T>(forward_list); }



		template<typename T, typename C, typename A>
		void parserDispatcher(std::set<T, C, A>& set)
		{ parseSet<T>(set); }

		template<typename T, typename C, typename A>
		void parserDispatcher(std::multiset<T, C, A>& set)
		{ parseSet<T>(set); }

		template<typename T, typename H, typename C, typename A>
		void parserDispatcher(std::unordered_set<T, H, C, A>& set)
		{ parseSet<T>(set); }

		template<typename T, typename H, typename C, typename A>
		void parserDispatcher(std::unordered_multiset<T, H, C, A>& set)
		{ parseSet<T>(set); }



		template<typename T1, typename T2>
		void parserDispatcher(std::pair<T1, T2>& pair)
		{
			lex.match(Token::L_BRACE);
			typename std::decay<T1>::type a;
			parserDispatcher(a);
			lex.match(Token::COMMA);
			typename std::decay<T2>::type b;
			parserDispatcher(b);
			lex.option(Token::COMMA);
			lex.match(Token::R_BRACE);
			pair = std::pair<T1, T2>{ std::move(a), std::move(b) };
		}

		template<typename T1, typename T2, typename C, typename A>
		void parserDispatcher(std::map<T1, T2, C, A>& map)
		{ parseMap<T1, T2>(map); }

		template<typename T1, typename T2, typename C, typename A>
		void parserDispatcher(std::multimap<T1, T2, C, A>& map)
		{ parseMap<T1, T2>(map); }

		template<typename T1, typename T2, typename H, typename C, typename A>
		void parserDispatcher(std::unordered_map<T1, T2, H, C, A>& map)
		{ parseMap<T1, T2>(map); }

		template<typename T1, typename T2, typename H, typename C, typename A>
		void parserDispatcher(std::unordered_multimap<T1, T2, H, C, A>& map)
		{ parseMap<T1, T2>(map); }



		template<class T>
		NonOrdinaryDispatch parserDispatcher(T& data)
		{
			if constexpr (std::is_class_v<T>)
			{
				parseConstructedClass(data, false);
				return {};
			}
			else
				static_assert(always_false_v<T>,
					"ezcfg: unsupported type. Use an aggregate class, arithmetic type, enum, or a supported STL container.");
		}

		Lexer lex;
	};
} /* namespace: ezcfg */
