#include <interpreter.hpp>
#include <serializer.hpp>
#include <iostream>
#include <vector>

enum class Drum { kick, hat, snare };

struct Hit
{
	unsigned tick;
	Drum drum;
	unsigned char velocity = 100;
};

int main()
{
	// Try 480 / 3 for a triplet, or set velocity to 300 to see a narrowing error.
	const char* pattern = R"(
	{
		{.tick = 0,       .drum = Drum::kick},
		{.tick = 480 / 2, .drum = Drum::hat, .velocity = 100 * 3 / 5},
		{.tick = 480,     .drum = Drum::snare},
	})";

	try
	{
		ezcfg::Interpreter input(pattern, false);
		std::vector<Hit> hits;
		input.parse(hits);
		if (input)
		{
			std::cerr << "Unexpected input after the pattern\n";
			return 1;
		}

		for (const auto& hit : hits)
			std::cout << ezcfg::serialize(hit) << '\n';
	}
	catch (const ezcfg::ParseError& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
