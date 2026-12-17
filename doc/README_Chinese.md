# easy_config

[![Ubuntu](https://github.com/incloon/easy_config/actions/workflows/ubuntu-unit.yml/badge.svg?branch=main)](https://github.com/incloon/easy_config/actions/workflows/ubuntu-unit.yml)
[![Windows](https://github.com/incloon/easy_config/actions/workflows/windows-unit.yml/badge.svg?branch=main)](https://github.com/incloon/easy_config/actions/workflows/windows-unit.yml)
[![macOS](https://github.com/incloon/easy_config/actions/workflows/macos-unit.yml/badge.svg?branch=main)](https://github.com/incloon/easy_config/actions/workflows/macos-unit.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](../LICENSE)
[![C++26](https://img.shields.io/badge/C%2B%2B-26-00599C.svg)](https://en.cppreference.com/cpp/26)
[![GCC 16.1+](https://img.shields.io/badge/GCC-16.1%2B%20--freflection-brightgreen.svg)](https://gcc.gnu.org/gcc-16/changes.html)
[![Header-only](https://img.shields.io/badge/header--only-yes-brightgreen.svg)](../include/)
[![在 Compiler Explorer 在线运行](https://img.shields.io/badge/Compiler_Explorer-Run_online-2F8D46.svg?logo=compilerexplorer&logoColor=white)](https://godbolt.org/z/vhaMdnPzK)

中文 | [English](../README.md) | [在 Compiler Explorer 运行](https://godbolt.org/z/vhaMdnPzK) | [示例](../examples/) | [Wiki](https://github.com/incloon/easy_config/wiki)

**把初始化列表从 `.cpp` 剪到 `.cfg`，保留原来的 C++ 类型。** `easy_config` 用 C++26
静态反射读取成员名、枚举项和构造函数签名。无需注册字段、生成代码或维护另一份配置结构。
运行时只解析[初始化语法的一个子集](#语法边界)，不调用编译器。

## 同一段鼓点，给编译器和解析器各读一次

假设鼓机用 480 个 tick 表示一拍。把下面这段初始化列表保存为 `beat.cfg`，不要加变量名：

```cpp
{
    {.tick = 0,       .drum = Drum::kick},
    {.tick = 480 / 2, .drum = Drum::hat, .velocity = 100 * 3 / 5},
    {.tick = 480,     .drum = Drum::snare},
}
```

第二下落在半拍处，力度是默认值的六成。程序只需要知道什么是一次击打。
把下面的代码保存为 `beat.cpp`：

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

在仓库根目录放好这两个文件，用 **GCC 16.1 或更新版本**运行：

```sh
g++ -std=c++26 -freflection -Iinclude beat.cpp -o beat
./beat
```

```text
{.tick = 0u, .drum = Drum::kick, .velocity = 100}
{.tick = 240u, .drum = Drum::hat, .velocity = 60}
{.tick = 480u, .drum = Drum::snare, .velocity = 100}
```

这里没有 `Hit` 的读写函数，也没有字符串到 `Drum` 的映射表。写出时，算式已经求值，
省略的成员有了实际值，枚举仍是可读的名字。`operator==` 只用于下面的对照实验。

**让编译器当裁判。** 把下面这几行插到 `main` 的末尾，重新编译并运行。C++ 编译器和
`easy_config` 现在读取的是同一个文件，程序会逐字段比较二者得到的值。

```cpp
const std::vector<Hit> compiled =
#include "beat.cfg"
;
if (compiled != hits) throw std::runtime_error("Different beats");
```

这段 `#include` 只用于对照自己编写的可信样例。实际加载配置时请去掉它：之后修改
`beat.cfg` 只需重新运行程序，无需编译。可以试试：

- 把 `480 / 2` 改成 `480 / 3`，第二下移到第 160 个 tick。
- 把力度换成 `300`。在 8 位 `unsigned char` 上，解析器会报告窄化错误，而不是写入 44。
- 在 `Hit` 末尾加一个 `bool muted = false;` 并重新编译。不改配置文件或读写代码，
  每行输出就会多出 `.muted = false`。

## 让构造函数校验配置

存得进一个字节，不代表是合法的鼓机参数。假设一次连击要求力度在 1 到 127 之间、
击打次数至少为 1。把约束写进类型，解析器只负责读参数：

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

`Roll` 没有默认构造函数，两个成员都是 `const`。解析器仍能直接创建它，也能逐个构造
`vector` 的元素。把 `{100}` 换成 `{200}`，抛出的是 `Roll` 自己的 `std::invalid_argument`。

- `construct<T>()` 推断唯一可访问、未删除的构造函数，不计拷贝和移动构造。可以省略有默认值的尾部参数。
- `constructWith<T, Args...>()` 明确指定读入的类型与个数，实际的 `T{...}` 由编译器决定。
  遇到重载、构造函数模板、可变参数或列表构造函数时用它。例如，接收 `std::initializer_list<int>`
  的类可以用 `constructWith<T, int, int>()` 读取 `{1, 2}`。
- `parse(T&)` 也可替换已有的、构造函数可推断且可赋值的对象。非聚合类不能用 `.member` 指定初始化。
- 参数是解析器持有的临时值。结果必须拷贝或接管它们。库会拒绝以 `string_view`、`span`、
  `reference_wrapper` 或 `initializer_list` 本身作为结果，也检查标准容器、`pair`、`tuple`、
  `optional`、`variant` 和 `expected` 中嵌套的借用类型与引用。自定义类是否保存了指针或视图仍需由作者保证。

## 接入项目

这是纯头文件库，没有外部运行时依赖。使用 CMake 3.30 或更新版本时，目标会传递头文件路径、
C++26 和 `-freflection` 选项：

```cmake
add_subdirectory(third/easy_config)
target_link_libraries(my_app PRIVATE ezcfg::ezcfg)
```

## 读取、更新和报错

| 接口 | 行为 |
| --- | --- |
| `Interpreter(path)` / `Interpreter(text, false)` | 从文件或内联文本开始读取。文件无法读取、内联文本为空或首个 token 非法时抛出 `ezcfg::ParseError`。 |
| `loadFile(path)` / `loadSource(text)` | 换一份输入。文件无法读取或内联文本为空时返回 `false`；加载时遇到词法错误会抛出异常。两种失败都会清空输入，不能继续读旧内容。 |
| `parse(value)` / `parse(a, b, ...)` | 依次写入一个或多个已有对象。顶层值可带分号；连续的算术表达式用分号分隔。 |
| `parseExpression()` | 求值并返回 `ezcfg::ArithmeticT`，可转换为数值类型，也可用 `visit` 查看实际求值类型。 |
| `static_cast<bool>(input)` | `true` 表示还有未读 token。读取单份配置时，别忘了像鼓机示例那样检查尾随输入。 |

**原地更新不等于重新初始化。** 假设 `Hit` 当前的力度为 80。再读入 `{.drum = Drum::hat}` 时，
`velocity` 有默认成员初始化器，因此保留 **80**，不会回到 100；`tick` 没有默认成员初始化器，
因此变为 0。新建的容器元素各自从自己的默认值开始。解析中途出错不会回滚已经完成的写入。
要安全替换正在使用的配置，请先读入新对象，确认没有尾随输入后再替换。

`ParseError` 提供 `file()`、`line()`、`column()` 和 `message()`。行号和字节列号从 1 开始；
内联文本的文件名为 `string`。未知枚举项的错误指向限定名开头，不是后面的逗号。
诊断默认只显示字符串的字节数。仅在调试非敏感数据时使用 `input.setDiagnosticStringPreview(true)`；
预览最多取前 64 个字节，转义控制字节，截断时加 `...`。

## 语法边界

| 类别 | 支持的写法与限制 |
| --- | --- |
| 聚合 | 位置初始化或 `.member = value`、`.member { value }`。同一层不能混用；指定项可跳过字段，但必须按声明顺序且不能重复。支持尾逗号。嵌套列表不能省略花括号，不支持有基类的聚合。 |
| 数值 | 布尔、单字节字符、十进制、二进制、十六进制、前导零八进制整数，以及十进制或十六进制的 `float`、`double`、`long double`。支持数字分隔符和标准类型后缀，不支持扩展浮点类型和自定义字面量。 |
| 表达式 | `+`、`-`、`*`、`/`、`%`、逗号和括号，遵循 C++ 优先级与算术转换。列表中的逗号表达式要加括号。花括号初始化检查窄化；除零、有符号溢出和浮点运算溢出报错。浮点字面量下溢可舍入到带符号的零。 |
| 字符串 | 普通字符串、`R"tag(...)tag"` 原始字符串和相邻字符串拼接。字符与字符串按字节处理，`\x` 保留低字节，未知转义保留被转义的字符。不支持 Unicode 前缀和通用字符转义。 |
| 枚举 | 根据目标类型匹配，`music::Drum::hat` 与 `Drum::hat` 都可以。普通枚举还允许裸枚举项和外围作用域限定。前导 `::` 要求完整作用域。不解析别名、`using` 声明或数字到枚举的强制转换。 |
| 定长数组 | 原生数组和 `std::array` 未写出的尾部元素做值初始化。`char`、`signed char`、`unsigned char` 原生数组还可用字符串初始化，须留出结尾空字符的位置。 |
| 标准库 | `std::string`、`pair`、`vector`、`deque`、`list`、`forward_list` 以及有序和无序的 `set`、`map` 及其 multi 变体。序列和集合读 `{a, b}`，映射读 `{{key, value}, ...}`，不模拟完整的容器构造函数集。 |
| 词法 | ASCII 标识符。`//`、`/* ... */` 和字面量外的 `#` 可作注释。反斜杠紧接换行才会续行。不支持声明、预处理指令、变量、函数调用或类型转换。 |

## 写出与往返

`<serializer.hpp>` 中的 `ezcfg::serialize(value)` 写出规范化的初始化文本。聚合按声明顺序写出
全部成员；无序容器沿用迭代顺序。往返保留值，不保留原有注释、算式或排版。

写出端会在编译期检查成员和容器元素的类型。请用 `std::string` 保存文本；`const char*`
不会被当成布尔值写出。非有限浮点数和没有对应枚举项的值会抛出 `std::domain_error`。
库无法从任意类的私有状态还原构造参数，因此不提供 `Roll` 这类非聚合对象的通用写出功能。

读写两端共用[聚合成员](../include/aggregate_info.hpp)和[枚举项](../include/enum_info.hpp)的反射信息。
编译期用 `^^T` 查询类型，`template for` 展开逐成员处理；运行时[词法分析器](../include/lexer.hpp)
记录输入位置，[解析器](../include/interpreter.hpp)按目标类型读值，[写出器](../include/serializer.hpp)按同一声明顺序生成文本。

## 运行测试

```sh
cmake -S . -B build -DCMAKE_CXX_COMPILER=g++
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

独立构建测试会获取 doctest。可用 `-DBUILD_TESTING=OFF` 跳过，或用
`-DFETCHCONTENT_SOURCE_DIR_DOCTEST=/path/to/doctest` 指定本地源码。
只运行与编译器对照的数值测试：`ctest --test-dir build -R numeric_test --output-on-failure`。

## 许可证

[MIT](../LICENSE)
