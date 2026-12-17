#include <interpreter.hpp>
#include <serializer.hpp>
#include <array>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

enum class Stage { fragment, compute };

struct Pass
{
	std::string name;
	Stage stage = Stage::fragment;
	std::array<unsigned, 2> groups = {1, 1};
	std::string shader;
	bool operator==(const Pass&) const = default;
};

struct Pipeline
{
	std::array<unsigned, 2> resolution;
	std::vector<Pass> passes;
	bool operator==(const Pipeline&) const = default;
};

Pipeline readPipeline(ezcfg::Interpreter input)
{
	Pipeline pipeline{};
	input.parse(pipeline);
	if (input) throw std::runtime_error("Unexpected input after the pipeline");
	return pipeline;
}

int main(int argc, char** argv)
{
	if (argc != 2)
	{
		std::cerr << "Usage: pipeline <pipeline.cfg>\n";
		return 1;
	}

	try
	{
		const auto pipeline = readPipeline(ezcfg::Interpreter(argv[1]));
		const auto snapshot = ezcfg::serialize(pipeline);
		// Compare values, not spelling: expressions and comments disappear.
		if (readPipeline(ezcfg::Interpreter(snapshot, false)) != pipeline)
			throw std::runtime_error("Round trip changed the pipeline");
		std::cout << snapshot << '\n';
	}
	catch (const std::runtime_error& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
