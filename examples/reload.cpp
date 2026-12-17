#include <interpreter.hpp>
#include <serializer.hpp>
#include <iostream>
#include <string>
#include <utility>

struct Server
{
	std::string host = "localhost";
	unsigned short port = 8080;
};

bool reload(Server& live, const std::string& text)
{
	// parse() updates fields as it goes. Only publish a complete, valid replacement.
	Server next{};
	try
	{
		ezcfg::Interpreter input(text, false);
		input.parse(next);
		if (input)
		{
			std::cout << "Rejected: expected one server\n";
			return false;
		}
	}
	catch (const ezcfg::ParseError& error)
	{
		std::cout << "Rejected: " << error.what() << '\n';
		return false;
	}

	live = std::move(next);
	return true;
}

int main()
{
	Server live;
	for (const char* text : {
		R"({.host = "studio", .port = 9000})",
		R"({.host = "unpublished", .port = -1})",
		R"({.host = "extra"}; {})",
		R"({.port = 8000 + 80})"})
	{
		if (reload(live, text)) std::cout << "Accepted\n";
		std::cout << "Live: " << ezcfg::serialize(live) << '\n';
	}
}
