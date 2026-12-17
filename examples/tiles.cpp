#include <interpreter.hpp>
#include <bit>
#include <iostream>
#include <stdexcept>
#include <vector>

class Tile
{
public:
	explicit Tile(unsigned width, unsigned height = 16) : width_(width), height_(height)
	{
		if (!std::has_single_bit(width) || !std::has_single_bit(height))
			throw std::invalid_argument("Tile dimensions must be powers of two");
	}

	void print() const { std::cout << width_ << " x " << height_ << '\n'; }

private:
	const unsigned width_, height_;
};

int main(int argc, char** argv)
{
	// Three top-level values: an inferred constructor, a typed one and a sequence.
	const char* source = argc > 1 ? argv[1] : "{4 * 8}; {64, 8}; {{8}, {16, 32}}";
	try
	{
		ezcfg::Interpreter input(source, false);
		const auto first = input.construct<Tile>();
		const auto second = input.constructWith<Tile, unsigned, unsigned>();
		std::vector<Tile> batch;
		input.parse(batch);
		if (input)
		{
			std::cerr << "Unexpected input after the tiles\n";
			return 1;
		}

		first.print();
		second.print();
		for (const auto& tile : batch) tile.print();
	}
	catch (const ezcfg::ParseError& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
	catch (const std::invalid_argument& error)
	{
		std::cerr << "Tile rejected: " << error.what() << '\n';
		return 1;
	}
}
