#include "common_test_header.h"
#include <interpreter.hpp>
#include <memory>
#include <string_view>

namespace
{
	struct Single
	{
		int value;
		explicit Single(int n) : value(n) {}
		Single(double) = delete;

	private:
		Single(const char*);
	};

	struct WithDefaults
	{
		int first;
		int second;
		std::string third;
		explicit WithDefaults(int a, int b = 17, const std::string& c = "default")
			: first(a), second(b), third(c) {}
	};

	struct AllDefaulted
	{
		int value;
		explicit AllDefaulted(int n = 42) : value(n) {}
	};

	struct Overloaded
	{
		int value;
		Overloaded() : value(-1) {}
		explicit Overloaded(int n) : value(n) {}
		explicit Overloaded(const std::string& s) : value(static_cast<int>(s.size())) {}
	};

	struct TemplateConstructor
	{
		int value;
		template<class T> explicit TemplateConstructor(T n) : value(static_cast<int>(n)) {}
	};

	struct PartlyTemplated
	{
		int value;
		explicit PartlyTemplated(int n) : value(n) {}
		template<class T> explicit PartlyTemplated(T n) : value(static_cast<int>(n)) {}
	};

	struct Variadic
	{
		int value;
		explicit Variadic(int n, ...) : value(n) {}
	};

	struct ListOnly
	{
		std::size_t size;
		explicit ListOnly(std::initializer_list<int> values) : size(values.size()) {}
	};

	struct UnsupportedAggregate
	{
		int* value;
	};

	struct UnsupportedNestedArgument
	{
		explicit UnsupportedNestedArgument(UnsupportedAggregate) {}
	};

	struct PointerOnly
	{
		explicit PointerOnly(int*) {}
	};

	struct MutableReference
	{
		explicit MutableReference(int&) {}
	};

	struct NoAccessibleConstructor
	{
		static NoAccessibleConstructor existing() { return NoAccessibleConstructor(); }
		explicit NoAccessibleConstructor(int) = delete;

	private:
		NoAccessibleConstructor() = default;
	};

	struct Immovable
	{
		const int value;
		explicit Immovable(int n) : value(n) {}
		Immovable(const Immovable&) = delete;
		Immovable(Immovable&&) = delete;
	};

	struct MoveOnly
	{
		std::unique_ptr<int> value;
		explicit MoveOnly(int n) : value(std::make_unique<int>(n)) {}
		MoveOnly(MoveOnly&&) = default;
		MoveOnly& operator=(MoveOnly&&) = default;
	};

	struct PairOfValues
	{
		int first;
		int second = 7;
	};

	struct NestedArguments
	{
		PairOfValues pair;
		std::vector<int> elements;
		MoveOnly owned;
		int last;
		NestedArguments(PairOfValues p, std::vector<int> v, MoveOnly m, int&& n)
			: pair(p), elements(std::move(v)), owned(std::move(m)), last(n) {}
	};

	struct AggregateWrapper
	{
		Single value;
	};

	template<class Fn>
	void checkParseError(std::string_view expected, Fn&& fn)
	{
		try
		{
			fn();
			FAIL("Expected ParseError");
		}
		catch (const ezcfg::ParseError& error)
		{
			CHECK(error.message().find(expected) != std::string::npos);
		}
	}
}

TEST_CASE("automatically construct and assign through one accessible constructor")
{
	ezcfg::Interpreter itp("{42,}; {17}; 5", false);
	CHECK(itp.construct<Single>().value == 42);
	Single previous(0);
	itp.parse(previous);
	CHECK(previous.value == 17);
	int trailing = 0;
	itp.parse(trailing);
	CHECK(trailing == 5);
}

TEST_CASE("automatic construction uses trailing C++ default arguments")
{
	ezcfg::Interpreter itp(R"({1}; {2, 3,}; {4, 5, "given",})", false);
	const auto first = itp.construct<WithDefaults>();
	CHECK(first.first == 1);
	CHECK(first.second == 17);
	CHECK(first.third == "default");
	const auto second = itp.construct<WithDefaults>();
	CHECK(second.first == 2);
	CHECK(second.second == 3);
	CHECK(second.third == "default");
	const auto third = itp.construct<WithDefaults>();
	CHECK(third.first == 4);
	CHECK(third.second == 5);
	CHECK(third.third == "given");
	ezcfg::Interpreter omitted("{}", false);
	CHECK(omitted.construct<AllDefaulted>().value == 42);
}

TEST_CASE("explicit argument types select an overload including zero arguments")
{
	ezcfg::Interpreter automatic("{9}", false);
	checkParseError("constructWith", [&] { automatic.construct<Overloaded>(); });

	ezcfg::Interpreter typed(R"({}; {9}; {"four"})", false);
	CHECK(typed.constructWith<Overloaded>().value == -1);
	CHECK((typed.constructWith<Overloaded, int>().value == 9));
	CHECK((typed.constructWith<Overloaded, const std::string&>().value == 4));

	ezcfg::Interpreter inaccessible("{1}", false);
	checkParseError("No accessible", [&] { inaccessible.construct<NoAccessibleConstructor>(); });
	ezcfg::Interpreter deleted("{1}", false);
	checkParseError("Cannot call", [&] { deleted.constructWith<NoAccessibleConstructor, int>(); });
}

TEST_CASE("automatic construction directs unsupported signatures to typed construction")
{
	ezcfg::Interpreter generic("{9}; {6}", false);
	checkParseError("constructWith", [&] { generic.construct<TemplateConstructor>(); });
	REQUIRE(generic.loadSource("{6}"));
	CHECK((generic.constructWith<TemplateConstructor, int>().value == 6));

	ezcfg::Interpreter mixed("{9}", false);
	checkParseError("Multiple constructors", [&] { mixed.construct<PartlyTemplated>(); });
	REQUIRE(mixed.loadSource("{6}"));
	CHECK((mixed.constructWith<PartlyTemplated, int>().value == 6));

	ezcfg::Interpreter variadic("{8, 12}", false);
	checkParseError("constructWith", [&] { variadic.construct<Variadic>(); });
	REQUIRE(variadic.loadSource("{8, 12}"));
	CHECK((variadic.constructWith<Variadic, int, int>().value == 8));

	ezcfg::Interpreter list("{{1, 2}}", false);
	checkParseError("constructWith", [&] { list.construct<ListOnly>(); });
	REQUIRE(list.loadSource("{1, 2}"));
	CHECK((list.constructWith<ListOnly, int, int>().size == 2));
	ezcfg::Interpreter pointer("{0}", false);
	checkParseError("constructWith", [&] { pointer.construct<PointerOnly>(); });
	ezcfg::Interpreter mutable_ref("{4}", false);
	checkParseError("constructWith", [&] { mutable_ref.construct<MutableReference>(); });
	ezcfg::Interpreter nested("{{0}}", false);
	checkParseError("constructWith", [&] { nested.construct<UnsupportedNestedArgument>(); });
}

TEST_CASE("constructor syntax errors do not replace the destination")
{
	WithDefaults previous(41, 42, "unchanged");
	for (const char* input : {"{}", "{1 2}", "{1, 2, \"three\", 4}", "{1, ,}", "{1, .second = 2}", "{1, \"wrong type\"}"})
	{
		INFO(input);
		ezcfg::Interpreter itp(input, false);
		CHECK_THROWS_AS(itp.parse(previous), ezcfg::ParseError);
		CHECK(previous.first == 41);
		CHECK(previous.second == 42);
		CHECK(previous.third == "unchanged");
	}

	Overloaded ambiguous(2);
	ezcfg::Interpreter designated("{ .value = 8 }", false);
	checkParseError("Designated initializers", [&] { designated.parse(ambiguous); });
	CHECK(ambiguous.value == 2);

	auto inaccessible = NoAccessibleConstructor::existing();
	ezcfg::Interpreter inaccessible_designated("{ .value = 8 }", false);
	checkParseError("Designated initializers", [&] { inaccessible_designated.parse(inaccessible); });

	ezcfg::Interpreter missing("{}", false);
	checkParseError("Too few", [&] { missing.constructWith<Overloaded, int>(); });
	ezcfg::Interpreter extra("{1}", false);
	checkParseError("Too many", [&] { extra.constructWith<Overloaded>(); });
}

TEST_CASE("return by value does not move an immovable result")
{
	ezcfg::Interpreter itp("{7}; {8}; {9}", false);
	auto first = itp.construct<Immovable>();
	CHECK(first.value == 7);
	auto second = itp.constructWith<Immovable, int>();
	CHECK(second.value == 8);
	checkParseError("use construct<T>()", [&] { itp.parse(second); });
	CHECK(second.value == 8);
}

TEST_CASE("constructor arguments share ordinary dispatch and nested construction")
{
	ezcfg::Interpreter itp("{{.first = 1}, {2, 3,}, {4}, 5 + 1}; {.value = {9}}", false);
	auto nested = itp.construct<NestedArguments>();
	CHECK(nested.pair.first == 1);
	CHECK(nested.pair.second == 7);
	CHECK(nested.elements == std::vector<int>{2, 3});
	REQUIRE(nested.owned.value);
	CHECK(*nested.owned.value == 4);
	CHECK(nested.last == 6);

	AggregateWrapper wrapper{Single(0)};
	itp.parse(wrapper);
	CHECK(wrapper.value.value == 9);
}

TEST_CASE("construction rejects known borrowing destinations")
{
	using Ref = std::reference_wrapper<const int>;
	const int backing = 4;
	Ref existing(backing);
	ezcfg::Interpreter assigned("{42}", false);
	checkParseError("borrowing type", [&] { assigned.parse(existing); });
	CHECK(&existing.get() == &backing);

	ezcfg::Interpreter typed("{42}", false);
	checkParseError("borrowing type", [&] { typed.constructWith<Ref, const int&>(); });

	ezcfg::Interpreter text(R"({"temporary"})", false);
	checkParseError("borrowing type", [&] { text.constructWith<std::string_view, std::string>(); });

	ezcfg::Interpreter span("{}", false);
	checkParseError("borrowing type", [&] { span.construct<std::span<const int>>(); });
}

TEST_CASE("typed construction rejects borrowed storage inside standard value types")
{
	using ViewEntry = std::pair<std::string_view, int>;
	using RefEntry = std::pair<const int&, int>;
	using Views = std::vector<std::string_view>;
	using Nested = std::map<std::string_view, std::array<int, 2>>;

	ezcfg::Interpreter entry(R"({"temporary", 1})", false);
	checkParseError("borrowing type", [&] { entry.constructWith<ViewEntry, const std::string&, int>(); });
	ezcfg::Interpreter refs("{1, 2}", false);
	checkParseError("borrowing type", [&] { refs.constructWith<RefEntry, const int&, int>(); });
	ezcfg::Interpreter views(R"({"temporary"})", false);
	checkParseError("borrowing type", [&] { views.constructWith<Views, std::string>(); });
	ezcfg::Interpreter nested("{}", false);
	checkParseError("borrowing type", [&] { nested.constructWith<std::tuple<std::optional<Nested>>>(); });
	ezcfg::Interpreter list("{1, 2}", false);
	checkParseError("borrowing type", [&] { list.constructWith<std::initializer_list<int>, int, int>(); });

	ezcfg::Interpreter owned(R"({"owned", 4})", false);
	const auto copy = owned.constructWith<std::pair<std::string, int>, const std::string&, int>();
	CHECK(copy.first == "owned");
	CHECK(copy.second == 4);
}

TEST_CASE("container values can use constructors without a default constructor")
{
	struct Batch
	{
		std::vector<Single> values;
		explicit Batch(std::vector<Single> entries) : values(std::move(entries)) {}
	};
	ezcfg::Interpreter itp("{{7}, {8},}; {{1, {9}},}; {{10}, 11}; {{{12}}}", false);
	std::vector<Single> values;
	std::map<int, MoveOnly> mapped;
	std::pair<Single, int> pair{Single(0), 0};
	itp.parse(values, mapped, pair);
	REQUIRE(values.size() == 2);
	CHECK(values[0].value == 7);
	CHECK(values[1].value == 8);
	REQUIRE(mapped.at(1).value);
	CHECK(*mapped.at(1).value == 9);
	CHECK(pair.first.value == 10);
	CHECK(pair.second == 11);
	const auto batch = itp.construct<Batch>();
	REQUIRE(batch.values.size() == 1);
	CHECK(batch.values[0].value == 12);
}
