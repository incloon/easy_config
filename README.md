# easy_config

[![Ubuntu](https://github.com/incloon/easy_config/actions/workflows/ubuntu-unit.yml/badge.svg?branch=main)](https://github.com/incloon/easy_config/actions/workflows/ubuntu-unit.yml)
[![Windows](https://github.com/incloon/easy_config/actions/workflows/windows-unit.yml/badge.svg?branch=main)](https://github.com/incloon/easy_config/actions/workflows/windows-unit.yml)
[![macOS](https://github.com/incloon/easy_config/actions/workflows/macos-unit.yml/badge.svg?branch=main)](https://github.com/incloon/easy_config/actions/workflows/macos-unit.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![C++26](https://img.shields.io/badge/C%2B%2B-26-00599C.svg)](https://en.cppreference.com/cpp/26)
[![GCC 16.1+](https://img.shields.io/badge/GCC-16.1%2B%20--freflection-brightgreen.svg)](https://gcc.gnu.org/gcc-16/changes.html)
[![Header-only](https://img.shields.io/badge/header--only-yes-brightgreen.svg)](include/)
[![Run in Compiler Explorer](https://img.shields.io/badge/Compiler_Explorer-Run_online-2F8D46.svg?logo=compilerexplorer&logoColor=white)](https://godbolt.org/z/vhaMdnPzK)

English | [中文](doc/README_Chinese.md) | [Run in Compiler Explorer](https://godbolt.org/z/vhaMdnPzK) | [Examples](examples/) | [Wiki](https://github.com/incloon/easy_config/wiki)

**Move the initializer list from `.cpp` to `.cfg`. Keep the C++ types.**
`easy_config` uses C++26 static reflection to discover member names, enumerators,
and constructor signatures. No field registration, code generation, or second
schema. At runtime it parses a [subset of initializer syntax](#syntax-and-limits)
without invoking a compiler.

## One drum beat, two readers

Suppose a drum machine counts 480 ticks per beat. Save this initializer list
as `beat.cfg`, without a variable declaration:

```cpp
{
    {.tick = 0,       .drum = Drum::kick},
    {.tick = 480 / 2, .drum = Drum::hat, .velocity = 100 * 3 / 5},
    {.tick = 480,     .drum = Drum::snare},
}
```

The hi-hat lands halfway through the beat at 60% of the default velocity.
All the program needs to define is what a hit looks like. Save this as `beat.cpp`:

```cpp
#include <interpreter.hpp>
#include <serializer.hpp>
#include <iostream>
#include <stdexcept>
#include <vector>

enum class Drum { kick, hat, snare };

struct Hit {
    unsigned tick;
    Drum drum;
    unsigned char velocity = 100;
    bool operator==(const Hit&) const = default;
};

int main() {
    ezcfg::Interpreter input("beat.cfg");
    std::vector<Hit> hits;
    input.parse(hits);
    if (input) throw std::runtime_error("Unexpected trailing input");

    for (const auto& hit : hits)
        std::cout << ezcfg::serialize(hit) << '\n';
}
```

With both files in the repository root and **GCC 16.1 or newer**, run:

```sh
g++ -std=c++26 -freflection -Iinclude beat.cpp -o beat
./beat
```

```text
{.tick = 0u, .drum = Drum::kick, .velocity = 100}
{.tick = 240u, .drum = Drum::hat, .velocity = 60}
{.tick = 480u, .drum = Drum::snare, .velocity = 100}
```

There is no reader or writer for `Hit` to maintain, and no lookup table for
`Drum`. The output shows the evaluated expressions and the defaults, with the
enum names intact. `operator==` is only needed for the experiment below.

**Let the compiler check the result.** Insert these lines at the end of `main`,
then rebuild and run. The C++ compiler and `easy_config` now read the very same
file, and the program compares the results member by member.

```cpp
const std::vector<Hit> compiled =
#include "beat.cfg"
;
if (compiled != hits) throw std::runtime_error("Different beats");
```

Only use that `#include` for a trusted test fixture you wrote yourself. Remove
it for normal use: you can now edit `beat.cfg` and rerun without recompiling.
A few things to try:

- Change `480 / 2` to `480 / 3`. The hi-hat moves to tick 160.
- Change the velocity to `300`. With an 8-bit `unsigned char`, the parser
  reports a narrowing conversion instead of storing 44.
- Add `bool muted = false;` to the end of `Hit` and recompile. Each output line
  gains `.muted = false` without a change to the file or the I/O code.

## Let a constructor enforce the rules

A number can fit in a byte and still make no sense to the drum machine.
Suppose a roll needs a velocity from 1 to 127 and at least one stroke. Put the
rules in the type and let the parser supply the arguments:

```cpp
#include <interpreter.hpp>
#include <stdexcept>
#include <vector>

struct Roll {
    const unsigned velocity, count;
    explicit Roll(unsigned v, unsigned n = 1) : velocity(v), count(n) {
        if (v == 0 || v > 127 || n == 0)
            throw std::invalid_argument("Invalid drum roll");
    }
};

int main() {
    ezcfg::Interpreter input("{100}; {60, 2 * 2}; {{90}, {80, 3}}", false);
    const auto single = input.construct<Roll>();
    const auto fill = input.constructWith<Roll, unsigned, unsigned>();
    std::vector<Roll> rolls;
    input.parse(rolls);
    return !input && single.count == 1 && fill.count == 4 &&
           rolls.size() == 2 && rolls[1].velocity == 80 ? 0 : 1;
}
```

`Roll` has no default constructor and both members are `const`. The parser can
still construct it directly or as an element of a `vector`. Change `{100}` to
`{200}` and you get `Roll`'s own `std::invalid_argument`.

- `construct<T>()` infers a single accessible, non-deleted constructor, excluding
  copy and move constructors. Trailing arguments with defaults may be omitted.
- `constructWith<T, Args...>()` specifies the types and number of values to read.
  The compiler resolves `T{...}`. Use it for overloads, constructor templates,
  variadic constructors, or list constructors. For a class taking an
  `std::initializer_list<int>`, use `constructWith<T, int, int>()` for `{1, 2}`.
- `parse(T&)` can replace an assignable object with an inferable constructor.
  Designators such as `.member` are only for aggregates.
- Arguments are temporary parser-owned values. The result must copy or take
  ownership of them. The library rejects `string_view`, `span`, `reference_wrapper`,
  and `initializer_list` as results. It also checks for borrowed types and references
  nested in supported containers, `pair`, `tuple`, `optional`, `variant`, and
  `expected`. It cannot tell whether a custom class stores a pointer or view.

## Integration

The library is header-only and has no external runtime dependencies. With CMake
3.30 or newer, the target supplies the include directory, C++26 and `-freflection`:

```cmake
add_subdirectory(third/easy_config)
target_link_libraries(my_app PRIVATE ezcfg::ezcfg)
```

## Reading, updating, and reporting errors

| API | Behavior |
| --- | --- |
| `Interpreter(path)` / `Interpreter(text, false)` | Start reading a file or inline text. An unreadable file, empty inline text, or invalid first token throws `ezcfg::ParseError`. |
| `loadFile(path)` / `loadSource(text)` | Switch inputs. An unreadable file or empty inline text returns `false`; a lexical error during loading throws. Both failures leave the input empty, with no old tokens to consume. |
| `parse(value)` / `parse(a, b, ...)` | Read one or more values into existing objects. Top-level values may end in a semicolon; separate consecutive arithmetic expressions with semicolons. |
| `parseExpression()` | Evaluate an expression and return `ezcfg::ArithmeticT`. Convert it to a number or use `visit` to inspect its evaluated type. |
| `static_cast<bool>(input)` | `true` if an unread token remains. For a single configuration, check for trailing input as in the drum machine example. |

**Updating is not reinitializing.** Suppose a `Hit` currently has velocity 80.
Read `{.drum = Drum::hat}` into it and `velocity` stays **80**, not 100, because
it has a default member initializer. `tick` has no such initializer, so it becomes
zero. New container elements start with their own defaults. Errors do not roll
back earlier writes. To replace a live configuration safely, parse into a fresh
object and check for trailing input before publishing it.

`ParseError` exposes `file()`, `line()`, `column()`, and `message()`. Lines and
byte columns are 1-based; inline text is reported as `string`. Unknown enumerators
are diagnosed at the start of the qualified name, not at the following comma.
String diagnostics show only the byte count by default. For non-sensitive data,
`input.setDiagnosticStringPreview(true)` enables previews. Previews take at most
64 input bytes, escape control bytes and mark truncation with `...`.

## Syntax and limits

| Category | Supported syntax and limits |
| --- | --- |
| Aggregates | Positional entries or `.member = value` and `.member { value }`. Do not mix the two styles in one list. Designators may skip fields but must be unique and in declaration order. Trailing commas are allowed. Nested lists need braces; aggregates with base classes are not supported. |
| Numbers | Booleans, single-byte characters, decimal, binary, hexadecimal and leading-zero octal integers, decimal or hexadecimal `float`, `double` and `long double`. Digit separators and standard type suffixes are supported, but not extended floating types or user-defined suffixes. |
| Expressions | `+`, `-`, `*`, `/`, `%`, comma and parentheses with C++ precedence and arithmetic conversions. Parenthesize comma expressions inside lists. Braced initialization checks narrowing. Division by zero, signed overflow and floating-point arithmetic overflow are errors. Floating literals may underflow to signed zero. |
| Strings | Ordinary strings, `R"tag(...)tag"` raw strings and adjacent string concatenation. Characters and strings are byte-oriented. `\x` keeps the low byte; unknown escapes keep the escaped character. No Unicode prefixes or universal character escapes. |
| Enums | Lookup starts from the destination type: both `music::Drum::hat` and `Drum::hat` can match. Unscoped enums also accept a bare name or enclosing scope. A leading `::` requires the full scope. No alias or `using` lookup or numeric enum casts. |
| Fixed arrays | Omitted trailing elements of native arrays and `std::array` are value-initialized. Native `char`, `signed char` and `unsigned char` arrays also accept strings with space for the terminating null. |
| Library types | `std::string`, `pair`, `vector`, `deque`, `list`, `forward_list`, ordered and unordered `set` and `map` families including multi variants. Sequences and sets read `{a, b}`, maps read `{{key, value}, ...}`. These are value lists, not the full container constructor sets. |
| Lexing | ASCII identifiers. `//`, `/* ... */` and `#` outside literals introduce comments. Only a backslash immediately followed by a newline splices lines. No declarations, preprocessor directives, variables, function calls or casts. |

## Writing and round trips

`ezcfg::serialize(value)` from `<serializer.hpp>` writes normalized initializer
text. Aggregates include all members in declaration order. Unordered containers
use their iteration order. Round trips preserve values, not comments, expressions,
or formatting.

The writer checks member and element types at compile time. Use `std::string`
for text; a `const char*` will not silently turn into a boolean. Non-finite
floats and enum values without a named enumerator throw `std::domain_error`.
There is no generic way to reconstruct constructor arguments from private state,
so constructor-based classes like `Roll` have no automatic writer.

Both directions share reflected [aggregate members](include/aggregate_info.hpp)
and [enumerators](include/enum_info.hpp). At compile time `^^T` supplies type
information and `template for` expands member handling. At runtime the
[lexer](include/lexer.hpp) tracks positions, the [parser](include/interpreter.hpp)
reads values by destination type, and the [writer](include/serializer.hpp)
uses the same declaration order.

## Running tests

```sh
cmake -S . -B build -DCMAKE_CXX_COMPILER=g++
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

A standalone test build fetches doctest. Use `-DBUILD_TESTING=OFF` to skip it
or `-DFETCHCONTENT_SOURCE_DIR_DOCTEST=/path/to/doctest` for a local checkout.
To run only the compiler comparisons: `ctest --test-dir build -R numeric_test --output-on-failure`.

## License

[MIT](LICENSE)
