# easy_config

[![Ubuntu](https://github.com/incloon/easy_config/actions/workflows/ubuntu-unit.yml/badge.svg?branch=main)](https://github.com/incloon/easy_config/actions/workflows/ubuntu-unit.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![C++26](https://img.shields.io/badge/C%2B%2B-26-00599C.svg)](https://en.cppreference.com/w/cpp/26)
[![GCC 16.1+](https://img.shields.io/badge/GCC-16.1%2B%20--freflection-brightgreen.svg)](https://gcc.gnu.org/gcc-16/changes.html)
[![Header-only](https://img.shields.io/badge/header--only-yes-brightgreen.svg)](include/)

English | [中文](doc/README_Chinese.md)

`easy_config` is a **C++26 static reflection** library for runtime parsing of aggregate initialization syntax into user-defined structs. Powered by **P2996 static reflection** (`^^T`, `nonstatic_data_members_of`, `identifier_of`, `[:member:]`, `template for`), it eliminates external code generation entirely — no separate compiler, no generated `.cpp` files, no CMake code-gen pipeline.

> **Requires GCC 16.1+** with `-std=c++26 -freflection`. MSVC and Apple Clang do not implement P2996 yet. GitHub Actions uses the official `gcc:16` image; hosted Ubuntu runners currently ship GCC 15 and cannot compile this library.

---

## Quick Example

Struct in `str.h`:

```cpp
struct Str {
    char c;
    int i;
    float f;
    std::string str;
    std::vector<int> v;
};
```

Input in `ini.txt`:

```
{
    .c = '\t',
    .i = (3u + 3) / 2,
    .f = 3333.e-3,
    .str = "this" " is string",
    .v = {1, 2, 3,},
};
```

Code:

```cpp
#include <str.h>
#include <interpreter.hpp>

int main() {
    ezcfg::Interpreter itp("ini.txt");
    Str str;
    itp.parse(str);
}
```

---

## Setup

```cmake
add_subdirectory(third/easy_config)
target_link_libraries(your_target PRIVATE ezcfg::ezcfg)
```

The `ezcfg::ezcfg` INTERFACE target adds the include path, `cxx_std_26`, and `-freflection`.

## Serialization

```cpp
#include <serializer.hpp>

auto text = ezcfg::serialize(str);
Str restored{};
ezcfg::Interpreter input(text, false);
input.parse(restored);
```

`serialize` returns C++-style initializer text for the supported types. It
writes every member of an aggregate in declaration order. It preserves values,
not input comments or formatting; unordered containers use their iteration
order. Non-finite floats and unnamed enum values throw `std::domain_error`.
Aggregates with base classes are not supported.

---

## API

```cpp
class Interpreter {
public:
    Interpreter();
    Interpreter(const std::string& str, bool is_file = true);

    bool loadFile(const std::string& file);
    bool loadSource(const std::string& source);

    template<typename T, typename... TS>
    void parse(T& data, TS&... datas);

    ArithmeticT parseExpression();
    explicit operator bool() const;
};
```

`Interpreter(path)` throws `ParseError` if the file cannot be opened. `loadFile` / `loadSource` return `false` instead.

### Constructing a non-aggregate class

Use `input.construct<Port>()` to read `{8080}` and return a new `Port` when
there is one accessible, non-deleted constructor other than copy and move
constructors. Arguments are read in declaration order; trailing default
arguments can be omitted.

For overloaded constructors, `input.constructWith<Port, int>()` supplies
the argument types explicitly. The library reads values of those types, then
C++ performs direct-list initialization. This also handles signatures whose
argument types or arity cannot be inferred, such as constructor templates
and `std::initializer_list` overloads.

Designators such as `{.value = 8080}` are rejected for non-aggregate classes.
`parse(T&)` constructs and assigns a replacement when the type is assignable.
Use the returning interface if the type is not assignable. The library does
not bypass access control or write private fields.

---

## Error Handling

Structured exceptions with file and 1-based line and byte-column information:

```cpp
class ParseError : public std::runtime_error {
    // what() → "file:line:col: error: message"
    const std::string& file() const noexcept;
    size_t line() const noexcept;
    size_t column() const noexcept;
};
```

---

## Supported Syntax

Input is a subset of C++ braced initialization, parsed at runtime:

- Designated initializers in **declaration order** (`.member = value` or `.member { value }`)
- Positional initialization (`{1, 2, 3}`)
- Omitted members: default member initializer is kept; otherwise value-initialized
- Boolean, integer, and floating-point literals
- Character and string literals (no Unicode prefixes)
- Comments (`//`, `/* */`) and line continuations (`\`)
- Arithmetic: `+`, `-`, `*`, `/`, `%`, `,`, `()`
  Expressions follow C++ promotions for the standard integer types and `float`,
  `double`, and `long double`. A braced initializer rejects narrowing. Invalid
  literals and undefined arithmetic (such as division by zero or signed
  overflow) throw `ParseError`. Extended floating-point and user-defined
  literal suffixes are not supported.
- Nested aggregates and the STL containers listed below
- Partial array initialization; remaining elements are value-initialized
- `char` / `signed char` / `unsigned char` arrays accept string literals
- Trailing commas; optional semicolon after the closing `}`

- Scoped and unscoped enums: `Mode::On` and `net::Mode::On` are accepted for
  `enum class`; an unscoped enum also accepts `On` or `net::On` in its actual
  enclosing scope. A leading `::` requires the full scope. Lookup uses the
  destination enum, not C++ aliases, using declarations, or numeric casts.

Other unsupported types are diagnosed rather than treated as aggregates.

### Remaining differences from C++

These are language-parser limits, not leftovers from the old code generator:

1. **No brace elision.** Nested arrays/structs need explicit braces (`{{1,2},{3,4}}`, not `{1,2,3,4}`).
2. Designated and positional initializers cannot be mixed in one list (same as C++20).
3. `std::array<T, N>` is parsed as a fixed-length array, not via its implementation data member.

Supported containers: `vector`, `deque`, `list`, `forward_list`, `set`, `map`, `unordered_set`, `unordered_map`, `array`, `pair` (and the multi/unordered variants).

---

## License

[MIT](LICENSE)
