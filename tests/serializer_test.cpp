#include "common_test_header.h"
#include <serializer.hpp>
#include <interpreter.hpp>

#include <limits>

namespace serialization_sample
{
	enum class Mode { Off, On, Active = On };
	enum State { Down, Up };

	struct Entry
	{
		std::string name;
		Mode mode;
		State state;
		bool operator==(const Entry&) const = default;
	};

	struct Config
	{
		std::string text;
		char quote;
		char bytes[4];
		unsigned char octets[2];
		int grid[2][2];
		std::array<int, 0> empty;
		int minimum;
		long long wide_minimum;
		unsigned long long maximum;
		float single;
		double negative_zero;
		long double extended;
		std::vector<Entry> entries;
		std::unordered_map<std::string, std::vector<bool>> flags;
		std::pair<std::forward_list<int>, std::multiset<int>> collections;

		bool operator==(const Config&) const = default;
	};
}

namespace
{
	template<class T>
	concept Serializable = requires(const T& value) { ezcfg::serialize(value); };

	struct ImplicitFlag
	{
		ImplicitFlag() = default;
		operator bool() const { return true; }
	};

	struct Endpoint { const char* host; int port; };
	struct Tree { int id; std::vector<Tree> children; };

	static_assert(!Serializable<const char*>);
	static_assert(!Serializable<ImplicitFlag>);
	static_assert(!Serializable<Endpoint>);
	static_assert(!Serializable<std::map<int, std::vector<Endpoint>>>);

	template<class T>
	T roundTrip(const T& original)
	{
		const auto text = ezcfg::serialize(original);
		INFO(text);
		T restored{};
		ezcfg::Interpreter input(text, false);
		input.parse(restored);
		CHECK_FALSE(input);
		return restored;
	}
}

TEST_CASE("C++ serialization round-trips nested data with lossless literals")
{
	using namespace serialization_sample;
	Config original{
		.text = "// left /* middle */ R\"quoted\" \\end\n\r\t",
		.quote = '\'',
		.bytes = {'/', '\0', '\377', '7'},
		.octets = {0, 255},
		.grid = {{1, 2}, {3, 4}},
		.empty = {},
		.minimum = std::numeric_limits<int>::min(),
		.wide_minimum = std::numeric_limits<long long>::min(),
		.maximum = std::numeric_limits<unsigned long long>::max(),
		.single = std::nextafter(1.0f, 2.0f),
		.negative_zero = -0.0,
		.extended = std::nextafter(1.0L, 2.0L),
		.entries = {{"one/*two*/", Mode::Active, Up}, {"three", Mode::Off, Down}},
		.flags = {{"yes", {true, false, true}}, {"no", {false}}},
		.collections = {{1, 2, 3}, {1, 1, 2}}
	};
	original.text.append("\0007\377f", 4);
	const auto restored = roundTrip(original);
	CHECK(restored == original);
	CHECK(std::signbit(restored.negative_zero));
	CHECK(roundTrip('/') == '/');
	CHECK(roundTrip(std::numeric_limits<float>::denorm_min()) == std::numeric_limits<float>::denorm_min());
	CHECK(roundTrip(std::numeric_limits<double>::max()) == std::numeric_limits<double>::max());
	CHECK(roundTrip(std::numeric_limits<long double>::max()) == std::numeric_limits<long double>::max());
	CHECK(roundTrip(std::numeric_limits<long double>::denorm_min()) == std::numeric_limits<long double>::denorm_min());
}

TEST_CASE("serialization retains character arrays, booleans and recursive aggregates")
{
	CHECK(ezcfg::serialize("ab") == R"({'a', 'b', '\000'})");
	CHECK(ezcfg::serialize(true) == "true");
	CHECK(ezcfg::serialize(Tree{1, {{2, {}}}}) == "{.id = 1, .children = {{.id = 2, .children = {}}}}");
}

TEST_CASE("serialization uses the first enum name and rejects unrepresentable values")
{
	using serialization_sample::Mode;
	CHECK(ezcfg::serialize(Mode::Active) == "serialization_sample::Mode::On");
	CHECK_THROWS_AS(ezcfg::serialize(static_cast<Mode>(99)), std::domain_error);
	CHECK_THROWS_AS(ezcfg::serialize(std::numeric_limits<double>::infinity()), std::domain_error);
	CHECK_THROWS_AS(ezcfg::serialize(std::numeric_limits<float>::quiet_NaN()), std::domain_error);
}
