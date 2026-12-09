#include "common_test_header.h"
#include <interpreter.hpp>
#include "test_struct.h"
using namespace std;



TEST_CASE("test struct parse")
{
	REQUIRE(args.argc() > 1);

	ezcfg::Interpreter itp(args.argv()[1]);
	REQUIRE(itp);

	TestStr rr;
	itp.parse(rr);

	CHECK(rr.a == 1);
	CHECK(rr.b == 6.4f);
	CHECK(rr.c == 115);
	CHECK(rr.d[0] == 'd');
	CHECK(rr.d[1] == 'e');
	CHECK(rr.e[0] == string("aa"));
	CHECK(rr.e[1] == string("ss"));
	CHECK(rr.f == "hello world");
	CHECK(rr.g.size() == 3);
	CHECK(rr.g[0] == 1);
	CHECK(rr.g[1] == 2);
	CHECK(rr.g[2] == 3);
	CHECK(rr.h.size() == 2);
	CHECK(rr.h[8.6] == 789);
	CHECK(rr.h[9.654] == 568);
	CHECK(rr.def_value1 == 2);
	CHECK(rr.def_value2 == 22);
}

TEST_CASE("expression parse test")
{
	ezcfg::Interpreter itp("(1), (1.5 + 1) * 2; 33 * -33",false);
	double a = itp.parseExpression();
	CHECK(a == ((1), (1.5 + 1) * 2));
	int b = itp.parseExpression();
	CHECK(b == (33 * -33));
}

struct Inner
{
	int x;
	int y = 9;
};

struct Outer
{
	Inner in;
	int z = 3;
};

TEST_CASE("nested struct and trailing defaults")
{
	ezcfg::Interpreter itp("{ .in = { .x = 4 } }", false);
	Outer o;
	itp.parse(o);
	CHECK(o.in.x == 4);
	CHECK(o.in.y == 9);
	CHECK(o.z == 3);
}

TEST_CASE("missing file throws ParseError")
{
	CHECK_THROWS_AS(ezcfg::Interpreter("no_such_file_ezcfg.cfg"), ezcfg::ParseError);
	try
	{
		ezcfg::Interpreter itp("no_such_file_ezcfg.cfg");
		FAIL("should throw");
	}
	catch (const ezcfg::ParseError& e)
	{
		CHECK(e.line() == 1);
		CHECK(e.column() == 1);
		CHECK(e.message() == "Cannot open file");
	}

	ezcfg::Interpreter itp;
	CHECK_FALSE(itp.loadFile("no_such_file_ezcfg.cfg"));
	CHECK_FALSE(itp);
}

TEST_CASE("parse error reports line")
{
	ezcfg::Interpreter itp("1 +\n@", false);
	try
	{
		itp.parseExpression();
		FAIL("should throw");
	}
	catch (const ezcfg::ParseError& e)
	{
		CHECK(e.file() == "string");
		CHECK(e.line() == 2);
		CHECK(e.column() == 1);
	}
}

TEST_CASE("wrong member name reports location")
{
	ezcfg::Interpreter itp("{ .nope = 1 }", false);
	Inner inner;
	try
	{
		itp.parse(inner);
		FAIL("should throw");
	}
	catch (const ezcfg::ParseError& e)
	{
		CHECK(e.line() == 1);
		CHECK(e.column() == 4);
		CHECK(e.message().find("Unknown, duplicate or out-of-order member") != std::string::npos);
		CHECK(e.message().find("nope") != std::string::npos);
	}
}

TEST_CASE("arithmetic field errors use the expression start")
{
	ezcfg::Interpreter itp("{\r\n  .x = 1 / 0\r\n}", false);
	Inner inner{};
	try
	{
		itp.parse(inner);
		FAIL("should throw");
	}
	catch (const ezcfg::ParseError& e)
	{
		CHECK(e.file() == "string");
		CHECK(e.line() == 2);
		CHECK(e.column() == 8);
		CHECK(e.message().find("zero") != std::string::npos);
	}
}

TEST_CASE("designated skip middle members")
{
	Inner inner{};
	ezcfg::Interpreter itp("{ .y = 8 }", false);
	itp.parse(inner);
	CHECK(inner.x == 0);
	CHECK(inner.y == 8);
}

TEST_CASE("positional aggregate init")
{
	Inner inner{};
	ezcfg::Interpreter itp("{ 4 }", false);
	itp.parse(inner);
	CHECK(inner.x == 4);
	CHECK(inner.y == 9);
}

struct Arr
{
	int v[3];
};

TEST_CASE("partial array init")
{
	Arr a{};
	ezcfg::Interpreter itp("{ .v = {1, 2} }", false);
	itp.parse(a);
	CHECK(a.v[0] == 1);
	CHECK(a.v[1] == 2);
	CHECK(a.v[2] == 0);
}

TEST_CASE("aggregate initializers reject malformed lists")
{
	for (const char* source : {
		"{ .x = 1 .y = 2 }", "{ 1 2 }", "{ .x = 1, .x = 2 }",
		"{ .y = 1, .x = 2 }", "{ .x = 1, 2 }", "{ 1, .y = 2 }",
		"{ .x 1 }", "{ . }", "{ 1, 2, 3 }"
	})
	{
		INFO(source);
		Inner inner{};
		ezcfg::Interpreter itp(source, false);
		CHECK_THROWS_AS(itp.parse(inner), ezcfg::ParseError);
	}
}

TEST_CASE("omitted aggregate fields retain existing initialized defaults only")
{
	Inner inner{4, 17};
	ezcfg::Interpreter itp("{}", false);
	itp.parse(inner);
	CHECK(inner.x == 0);
	CHECK(inner.y == 17);
	ezcfg::Interpreter direct("{ .x { 3 }, }", false);
	direct.parse(inner);
	CHECK(inner.x == 3);
	CHECK(inner.y == 17);
}

TEST_CASE("invalid designators do not clear fields skipped by mistake")
{
	struct Config { int x, y, z; };
	for (const char* source : {"{.typo = 9}", "{.z 9}", "{. = 9}", "{.z = }"})
	{
		INFO(source);
		Config data{4, 5, 6};
		CHECK_THROWS_AS(ezcfg::Interpreter(source, false).parse(data), ezcfg::ParseError);
		CHECK(data.x == 4);
		CHECK(data.y == 5);
		CHECK(data.z == 6);
	}
	for (const char* source : {"{.x = 9, .typo = 1}", "{.x = 9, .x = 1}"})
	{
		INFO(source);
		Config data{4, 5, 6};
		CHECK_THROWS_AS(ezcfg::Interpreter(source, false).parse(data), ezcfg::ParseError);
		CHECK(data.x == 9);
		CHECK(data.y == 5);
		CHECK(data.z == 6);
	}
}

TEST_CASE("each container element starts with its own defaults")
{
	struct Entry
	{
		int id;
		int value = 9;
		auto operator<=>(const Entry&) const = default;
	};
	const char* source = "{{.id = 1, .value = 21}, {.id = 2},}";
	const auto verify = [&](auto entries) {
		ezcfg::Interpreter(source, false).parse(entries);
		auto it = entries.begin();
		REQUIRE(it != entries.end());
		CHECK(it++->value == 21);
		REQUIRE(it != entries.end());
		CHECK(it++->value == 9);
		CHECK(it == entries.end());
	};
	verify(std::vector<Entry>{});
	verify(std::forward_list<Entry>{});
	verify(std::set<Entry>{});
}
