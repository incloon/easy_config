#include "common_test_header.h"
#include <interpreter.hpp>

namespace lib_config::net
{
	enum State { Idle, Ready, Stopped = -3 };
	enum class Mode : unsigned { Off, On = 5, Active = On };
	struct Device
	{
		enum class Access { Closed, Open };
		enum Link { Down, Up };
		Mode mode;
		State state;
		Access access;
		Link link;
	};
	enum { Automatic = 12 };
}

TEST_CASE("enums match named enumerators in their reflected scopes")
{
	using namespace lib_config::net;
	for (const char* source : {"Mode::On", "net::Mode::On", "::lib_config::net::Mode::Active", "{Mode::On,}"})
	{
		INFO(source);
		Mode mode{};
		ezcfg::Interpreter(source, false).parse(mode);
		CHECK(mode == Mode::On);
	}
	for (const char* source : {"Stopped", "State::Stopped", "net::Stopped", "::lib_config::net::Stopped"})
	{
		INFO(source);
		State state{};
		ezcfg::Interpreter(source, false).parse(state);
		CHECK(state == Stopped);
	}
	decltype(Automatic) automatic{};
	ezcfg::Interpreter("net::Automatic", false).parse(automatic);
	CHECK(automatic == Automatic);

	Device device{};
	ezcfg::Interpreter("{.mode { Mode::On }, .state = Ready, .access = Device::Access::Open, .link = Device::Up}", false).parse(device);
	CHECK(device.mode == Mode::On);
	CHECK(device.state == Ready);
	CHECK(device.access == Device::Access::Open);
	CHECK(device.link == Device::Up);
	std::vector<Mode> modes;
	ezcfg::Interpreter("{Mode::On, Mode::Off}", false).parse(modes);
	CHECK(modes == std::vector<Mode>{Mode::On, Mode::Off});
}

TEST_CASE("invalid enumerators point to their spelling, not the following token")
{
	using lib_config::net::Mode;
	for (const std::string& source : std::vector<std::string>{
		"\n  Mode::Missing", "{\n  ::Mode::On,}", "\n  Wrong::On\n  ;", "\n  Mode::" + std::string(500, 'a') + "tail"})
	{
		INFO(source);
		Mode mode = Mode::Off;
		try
		{
			ezcfg::Interpreter(source, false).parse(mode);
			FAIL("Expected ParseError");
		}
		catch (const ezcfg::ParseError& error)
		{
			CHECK(error.line() == 2);
			CHECK(error.column() == 3);
			CHECK(error.message().find("Unknown enumerator") != std::string::npos);
			CHECK(error.message().find("tail") == std::string::npos);
		}
		CHECK(mode == Mode::Off);
	}
}

TEST_CASE("enums reject unknown names and mismatched qualifiers")
{
	using lib_config::net::Mode;
	for (const char* source : {"On", "Mode::Missing", "Wrong::Mode::On", "::Mode::On",
		"net::On", "State::On", "Mode::", "Mode::On::Extra", "5"})
	{
		INFO(source);
		Mode mode = Mode::Off;
		CHECK_THROWS_AS(ezcfg::Interpreter(source, false).parse(mode), ezcfg::ParseError);
		CHECK(mode == Mode::Off);
	}
}
