# easy_config

[![Ubuntu](https://github.com/incloon/easy_config/actions/workflows/ubuntu-unit.yml/badge.svg?branch=main)](https://github.com/incloon/easy_config/actions/workflows/ubuntu-unit.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![C++26](https://img.shields.io/badge/C%2B%2B-26-00599C.svg)](https://en.cppreference.com/cpp/26)
[![GCC 16.1+](https://img.shields.io/badge/GCC-16.1%2B%20--freflection-brightgreen.svg)](https://gcc.gnu.org/gcc-16/changes.html)
[![Header-only](https://img.shields.io/badge/header--only-yes-brightgreen.svg)](include/)

English | [中文](doc/README_Chinese.md)

`easy_config` is a header-only C++ library for reading and writing C++-style
configuration text. It uses C++26 static reflection to derive field names and
types from your own structs. No field registration or code generation is needed.

## Quick start

```cpp
#include <interpreter.hpp>
#include <serializer.hpp>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

struct Config {
    unsigned port = 80;
    std::string name;
    std::vector<std::string> peers;
};

int main() {
    ezcfg::Interpreter input(R"cfg({
        .port = 8000 + 80,
        .name = "demo",
        .peers = {"localhost",},
    })cfg", false);

    Config config{};
    input.parse(config);
    if (input) throw std::runtime_error("Unexpected trailing input");
    std::cout << ezcfg::serialize(config) << '\n';
}
```

To read the same text from a file instead, use `ezcfg::Interpreter input("app.cfg");`.

## Requirements and integration

Use **GCC 16.1 or newer** with `-std=c++26 -freflection`. With CMake, use
**3.30 or newer** and add the repository to your application:

```cmake
add_subdirectory(third/easy_config)
target_link_libraries(my_app PRIVATE ezcfg::ezcfg)
```

The target supplies the include directory and compiler flags. The library has
no external runtime dependencies. To compile the example without CMake, save it
as `demo.cpp` in the repository root and run:

```sh
g++ -std=c++26 -freflection -Iinclude demo.cpp -o demo
./demo
```

## Reading input

| API | Behavior |
| --- | --- |
| `Interpreter(path)` / `Interpreter(text, false)` | Open a file or read inline text. An unreadable file or empty inline text throws `ezcfg::ParseError`. |
| `loadFile(path)` / `loadSource(text)` | Replace the input. An unreadable file or empty inline text returns `false`; malformed tokens can still throw. |
| `parse(value)` / `parse(a, b, ...)` | Read one value, or several in sequence, into existing objects. Top-level values may be followed by a semicolon; use semicolons to separate arithmetic expressions. |
| `parseExpression()` | Evaluate an arithmetic expression and return `ezcfg::ArithmeticT`. Convert the result to a numeric type or use `visit` to inspect its evaluated type. |
| `static_cast<bool>(input)` | `true` if an unread token remains. A successful `parse` does not require end of input. |

`ParseError` exposes `file()`, `line()`, `column()`, and `message()`. Lines and
byte columns are 1-based; inline text is reported as `string`.

`parse` updates aggregates and containers in place. An omitted aggregate member
with a default member initializer **keeps its current value**; the initializer
is not run again. Other omitted members are value-initialized. New container
elements are read independently, with their own defaults. An error can leave
previously read fields or elements updated. To replace a live configuration only
on success, parse into a fresh object and check for trailing input first.

### Non-aggregate classes

```cpp
#include <interpreter.hpp>

class Port {
public:
    explicit Port(unsigned value) : value_(value) {}
    unsigned value() const { return value_; }
private:
    unsigned value_;
};

int main() {
    ezcfg::Interpreter input("{8080}; {8081}", false);
    auto first = input.construct<Port>();
    auto second = input.constructWith<Port, unsigned>();
    return first.value() == 8080 && second.value() == 8081 && !input ? 0 : 1;
}
```

- `construct<T>()` infers one accessible, non-deleted constructor, excluding
  copy and move constructors. It accepts omitted trailing default arguments.
- Use `constructWith<T, Args...>()` for overloads and signatures that cannot
  be inferred, such as constructor templates, variadic constructors, and
  `initializer_list`. The supplied types and arity tell the parser what to
  read; the compiler performs `T{...}`. For a list constructor taking
  `std::initializer_list<int>`, use `constructWith<T, int, int>()` for `{1, 2}`.
- `parse(T&)` can construct and assign a replacement for an assignable class
  with an inferable constructor. Use the returning API for non-assignable
  classes. `.member` cannot be used to construct a non-aggregate class.
- Constructor arguments are temporary parser-owned values. The result must
  copy or take ownership of them, not store references, pointers, or views into
  them. Known borrowing targets (`std::reference_wrapper`, `std::span`, and
  `std::basic_string_view`) are rejected. This cannot be inferred for custom types.

## Syntax and limits

- Aggregates support positional lists or designators (`.member = value`,
  `.member { value }`). Designators must follow declaration order and cannot be
  mixed with positional entries in one list. Nested lists need explicit braces;
  aggregates with base classes are not supported.
- Literals support standard integer and floating-point types (`float`, `double`,
  `long double`), booleans, characters, and strings. Adjacent strings concatenate;
  raw strings, `//`, `/* */`, and line splices are supported. Unicode prefixes,
  extended floating-point types, and user-defined suffixes are not supported.
- Expressions support `+`, `-`, `*`, `/`, `%`, comma, and parentheses. The parser
  checks narrowing in brace initializers, signed overflow, and division by zero.
  Floating-point literals can round to signed zero on underflow; overflowing
  literals are rejected.
- Enums are resolved within the destination type: `net::Mode::On` or `Mode::On`
  for a scoped enum; an unscoped enum additionally allows its bare enumerator or
  enclosing scope. A leading `::` requires the full scope. There is no C++ alias
  or `using` lookup and no numeric enum cast syntax.
- Fixed arrays, including `std::array`, allow partial initialization; remaining
  elements are value-initialized. `char`, `signed char`, and `unsigned char` arrays
  can also be initialized from string literals. Supported library types include
  `std::string`, `pair`, `vector`, `deque`, `list`, `forward_list`, and the ordered
  and unordered `set` and `map` families, including their multi variants.

## Writing values

`ezcfg::serialize(value)` from `<serializer.hpp>` produces normalized initializer
text for supported scalars, enums, aggregates, and containers. It writes all
aggregate members in declaration order and uses the iteration order of unordered
containers. It preserves values, not comments, expressions, or original formatting.
Non-finite floats and enum values with no named enumerator are rejected. There is
no generic writer for constructor-based user classes.

## Running tests

From the repository root, with `g++` pointing to GCC 16.1 or newer:

```sh
cmake -S . -B build -DCMAKE_CXX_COMPILER=g++
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

A standalone test build fetches doctest. Use `-DBUILD_TESTING=OFF` to skip that
dependency or `-DFETCHCONTENT_SOURCE_DIR_DOCTEST=/path/to/doctest` to use a local
checkout of the pinned version. Run `ctest --test-dir build -R numeric_test
--output-on-failure` to run only the compiler comparison tests.

## License

[MIT](LICENSE)
