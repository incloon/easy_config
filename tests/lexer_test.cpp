#include "common_test_header.h"
#include <lexer.hpp>

namespace
{
	template<class F>
	void checkErrorLocation(F fn, const char* file, std::size_t line, std::size_t column)
	{
		try
		{
			fn();
			FAIL("Expected a ParseError");
		}
		catch (const ezcfg::ParseError& error)
		{
			CHECK(error.file() == file);
			CHECK(error.line() == line);
			CHECK(error.column() == column);
		}
	}
}

TEST_CASE("lex")
{
	REQUIRE(args.argc() > 1);

	ezcfg::Lexer lex;
	REQUIRE(lex.loadFile(args.argv()[1]));

	REQUIRE(lex);
	REQUIRE(lex.getToken() == ezcfg::Token::SCOPE);
	REQUIRE(lex.next() == ezcfg::Token::L_ANGLE_BRACKET);
	REQUIRE(lex.next() == ezcfg::Token::L_BRACE);
	REQUIRE(lex.next() == ezcfg::Token::L_BRACE);
	REQUIRE(lex.next() == ezcfg::Token::R_BRACE);
	REQUIRE(lex.next() == ezcfg::Token::R_BRACE);
	REQUIRE(lex.next() == ezcfg::Token::L_BRACKET);
	REQUIRE(lex.next() == ezcfg::Token::L_BRACKET);
	REQUIRE(lex.next() == ezcfg::Token::R_BRACKET);
	REQUIRE(lex.next() == ezcfg::Token::R_BRACKET);
	REQUIRE(lex.next() == ezcfg::Token::L_PARENTHESIS);
	REQUIRE(lex.next() == ezcfg::Token::L_PARENTHESIS);
	REQUIRE(lex.next() == ezcfg::Token::R_PARENTHESIS);
	REQUIRE(lex.next() == ezcfg::Token::R_PARENTHESIS);
	REQUIRE(lex.next() == ezcfg::Token::R_ANGLE_BRACKET);
	REQUIRE(lex.next() == ezcfg::Token::R_ANGLE_BRACKET);
	REQUIRE(lex.next() == ezcfg::Token::DOT);
	REQUIRE(lex.next() == ezcfg::Token::DOT);
	REQUIRE(lex.next() == ezcfg::Token::COMMA);
	REQUIRE(lex.next() == ezcfg::Token::COMMA);
	REQUIRE(lex.next() == ezcfg::Token::SEMICOLON);
	REQUIRE(lex.next() == ezcfg::Token::SEMICOLON);
	REQUIRE(lex.next() == ezcfg::Token::EQU);
	REQUIRE(lex.next() == ezcfg::Token::ADD);
	REQUIRE(lex.next() == ezcfg::Token::ADD);
	REQUIRE(lex.next() == ezcfg::Token::SUB);
	REQUIRE(lex.next() == ezcfg::Token::SUB);

	REQUIRE(lex.next() == ezcfg::Token::INT);
	REQUIRE(char(lex.getNumber()) == 'a');
	REQUIRE(lex.next() == ezcfg::Token::INT);
	REQUIRE(char(lex.getNumber()) == 'n');
	REQUIRE(lex.next() == ezcfg::Token::INT);
	REQUIRE(char(lex.getNumber()) == '*');
	REQUIRE(lex.next() == ezcfg::Token::INT);
	REQUIRE(char(lex.getNumber()) == '\n');
	REQUIRE(lex.next() == ezcfg::Token::INT);
	REQUIRE(char(lex.getNumber()) == '\075');
	REQUIRE(lex.next() == ezcfg::Token::INT);
	REQUIRE(char(lex.getNumber()) == '\55');
	REQUIRE(lex.next() == ezcfg::Token::INT);
	REQUIRE(char(lex.getNumber()) == '\x0f');
	REQUIRE(lex.next() == ezcfg::Token::STR);
	REQUIRE(lex.getTokenText() == "this is string\n\"esc\"");

	REQUIRE(lex.next() == ezcfg::Token::INT);
	REQUIRE(bool(lex.getNumber()) == true);
	REQUIRE(lex.getTokenText() == "true");
	REQUIRE(lex.next() == ezcfg::Token::INT);
	REQUIRE(bool(lex.getNumber()) == false);
	REQUIRE(lex.getTokenText() == "false");

	REQUIRE(lex.next() == ezcfg::Token::STR);
	REQUIRE(lex.getTokenText() == "\n)\\\na\"\n");

	REQUIRE(lex.next() == ezcfg::Token::ID);
	REQUIRE(lex.getTokenText() == "_0identify");

	REQUIRE(lex.next() == ezcfg::Token::INT);
	REQUIRE(size_t(lex.getNumber()) == 0666);
	REQUIRE(lex.next() == ezcfg::Token::INT);
	REQUIRE(size_t(lex.getNumber()) == 96354);
	REQUIRE(lex.next() == ezcfg::Token::INT);
	REQUIRE(size_t(lex.getNumber()) == 0xffe55);
	REQUIRE(lex.next() == ezcfg::Token::FLOAT);
	REQUIRE(float(lex.getNumber()) == 3.6f);
	REQUIRE(lex.next() == ezcfg::Token::FLOAT);
	REQUIRE(static_cast<long double>(lex.getNumber()) == 5.999L);
	REQUIRE(lex.next() == ezcfg::Token::FLOAT);
	REQUIRE(double(lex.getNumber()) == 0xff.55ap-06);
	REQUIRE(lex.next() == ezcfg::Token::FLOAT);
	REQUIRE(double(lex.getNumber()) == .566e80);

	REQUIRE(lex.next() == ezcfg::Token::END);
}

TEST_CASE("quoted text keeps comment markers and normalizes physical newlines")
{
	ezcfg::Lexer quoted(R"cpp("a/*b*/"/* delimiter */"//c")cpp", false);
	REQUIRE(quoted.getToken() == ezcfg::Token::STR);
	CHECK(quoted.getTokenText() == "a/*b*///c");
	ezcfg::Lexer raw("R\\\r\n\"tag(a\r\n)ta\\\r//b # /*)tag\"# join\r\"c\\\nd\"/Rother", false);
	REQUIRE(raw.getToken() == ezcfg::Token::STR);
	CHECK(raw.getTokenText() == "a\n)ta\\\n//b # /*cd");
	REQUIRE(raw.next() == ezcfg::Token::DIV);
	REQUIRE(raw.next() == ezcfg::Token::ID);
	CHECK(raw.getTokenText() == "Rother");

	REQUIRE(raw.loadSource("valueR\"ordinary\""));
	CHECK(raw.getTokenText() == "valueR");
	REQUIRE(raw.next() == ezcfg::Token::STR);
	CHECK(raw.getTokenText() == "ordinary");
	CHECK(raw);
	CHECK(raw.next() == ezcfg::Token::END);
}

TEST_CASE("lexer reports a current token even at the physical end")
{
	ezcfg::Lexer lex;
	CHECK_FALSE(lex);
	CHECK(lex.next() == ezcfg::Token::END);
	REQUIRE(lex.loadSource("last"));
	REQUIRE(lex);
	CHECK(lex.getToken() == ezcfg::Token::ID);
	CHECK(lex.getTokenText() == "last");
	CHECK(lex.next() == ezcfg::Token::END);
	CHECK_FALSE(lex);
	CHECK(lex.next() == ezcfg::Token::END);
}

TEST_CASE("lexer reloads from files and strings with pending lookahead")
{
	REQUIRE(args.argc() > 1);
	const char* file = args.argv()[1];
	ezcfg::Lexer lex;
	REQUIRE(lex.loadFile(file));
	REQUIRE(lex.next() == ezcfg::Token::L_ANGLE_BRACKET);
	REQUIRE(lex.loadSource(" R\"(new)\"Rtail"));
	REQUIRE(lex.getToken() == ezcfg::Token::STR);
	CHECK(lex.getTokenText() == "new");
	CHECK(lex.currentFilename() == "string");
	CHECK(lex.getLineNum() == 1);
	CHECK(lex.getColumnNum() == 2);

	REQUIRE(lex.loadFile(file));
	REQUIRE(lex.getToken() == ezcfg::Token::SCOPE);
	checkErrorLocation([&] { lex.match(ezcfg::Token::INT); }, file, 1, 6);
}

TEST_CASE("failed reloads discard the old token, cursor and partial new input")
{
	ezcfg::Lexer lex;
	const auto checkEmpty = [&] {
		CHECK_FALSE(lex);
		CHECK(lex.getToken() == ezcfg::Token::END);
		CHECK(lex.getTokenText().empty());
		CHECK(lex.currentFilename().empty());
		CHECK(lex.getLineNum() == 1);
		CHECK(lex.getColumnNum() == 1);
		CHECK(lex.next() == ezcfg::Token::END);
	};

	REQUIRE(lex.loadSource("\n old pending"));
	CHECK_FALSE(lex.loadFile("no_such_file_ezcfg.cfg"));
	checkEmpty();
	REQUIRE(lex.loadSource("old pending"));
	CHECK_FALSE(lex.loadSource(""));
	checkEmpty();
	REQUIRE(lex.loadSource("old pending"));
	checkErrorLocation([&] { (void)lex.loadSource("\n  0b2 unexpected"); }, "string", 2, 3);
	checkEmpty();

	REQUIRE(lex.loadSource("42"));
	CHECK(static_cast<int>(lex.getNumber()) == 42);
}

TEST_CASE("lexer distinguishes all input bytes from EOF and raw-string syntax")
{
	const char high = static_cast<char>(0xff);
	const std::string bytes{high, '\2', '\0'};
	ezcfg::Lexer lex("\"" + bytes + "\"/*" + bytes + "*/ R\"(" + bytes + ")\" '" + high + "'", false);
	REQUIRE(lex.getToken() == ezcfg::Token::STR);
	CHECK(lex.getTokenText() == bytes + bytes);
	REQUIRE(lex.next() == ezcfg::Token::INT);
	CHECK(static_cast<char>(lex.getNumber()) == high);
	CHECK(lex);
	CHECK(lex.next() == ezcfg::Token::END);
	for (const char byte : bytes)
		CHECK_THROWS_AS(ezcfg::Lexer(std::string(1, byte), false), ezcfg::ParseError);
}

TEST_CASE("line comments terminate at EOF without a final newline")
{
	for (const char* tail : {"// comment", "# comment", "/\\\r\n/ spliced\\\rline", "# trailing \\"})
	{
		INFO(tail);
		ezcfg::Lexer lex(std::string("id ") + tail, false);
		REQUIRE(lex.getToken() == ezcfg::Token::ID);
		CHECK(lex.next() == ezcfg::Token::END);
		CHECK_FALSE(lex);
		REQUIRE(lex.loadSource(tail));
		CHECK_FALSE(lex);
	}
}

TEST_CASE("lexer uses physical token starts across logical newlines")
{
	ezcfg::Lexer lex("\r\r\nba\\\rr\n  \"left\" /* gap */ R\"(right)\"\r  @", false);
	REQUIRE(lex.getToken() == ezcfg::Token::ID);
	CHECK(lex.getTokenText() == "bar");
	checkErrorLocation([&] { lex.match(ezcfg::Token::INT); }, "string", 3, 1);
	REQUIRE(lex.next() == ezcfg::Token::STR);
	CHECK(lex.getTokenText() == "leftright");
	CHECK(lex.getLineNum() == 5);
	CHECK(lex.getColumnNum() == 3);
	checkErrorLocation([&] { lex.next(); }, "string", 6, 3);
}

TEST_CASE("unterminated comments and literals diagnose their opening")
{
	for (const char* source : {
		"  /* no end\r\nmore", "  \"ordinary", "  \"escaped\\", "  'a", "  '\\",
		"  R\"tag(raw\ntext", "  R\"tag"
	})
	{
		INFO(source);
		checkErrorLocation([&] { ezcfg::Lexer(source, false); }, "string", 1, 3);
	}
	checkErrorLocation([] { ezcfg::Lexer(" \"ok\"\r\n  R\"(missing", false); }, "string", 2, 3);
	checkErrorLocation([] { ezcfg::Lexer(" \"ok\"\r\n  /* missing", false); }, "string", 2, 3);
}
