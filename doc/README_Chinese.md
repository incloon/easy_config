# easy_config

[![Ubuntu](https://github.com/incloon/easy_config/actions/workflows/ubuntu-unit.yml/badge.svg?branch=main)](https://github.com/incloon/easy_config/actions/workflows/ubuntu-unit.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](../LICENSE)
[![C++26](https://img.shields.io/badge/C%2B%2B-26-00599C.svg)](https://en.cppreference.com/cpp/26)
[![GCC 16.1+](https://img.shields.io/badge/GCC-16.1%2B%20--freflection-brightgreen.svg)](https://gcc.gnu.org/gcc-16/changes.html)
[![Header-only](https://img.shields.io/badge/header--only-yes-brightgreen.svg)](../include/)

中文 | [English](../README.md)

`easy_config` 是一个纯头文件 C++ 库，用于读写 C++ 风格的配置文本。它通过 C++26
静态反射直接获取结构体的成员名称和类型，不需要注册字段或生成代码。

## 快速开始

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

如果配置文本保存在文件中，改用 `ezcfg::Interpreter input("app.cfg");` 即可。

## 环境要求与接入

需要 **GCC 16.1 或更新版本**，启用 `-std=c++26 -freflection`。若使用 CMake，
需要 **3.30 或更新版本**；在应用项目中加入本库：

```cmake
add_subdirectory(third/easy_config)
target_link_libraries(my_app PRIVATE ezcfg::ezcfg)
```

目标会传递头文件路径和编译选项，本库没有外部运行时依赖。不使用 CMake 时，
可以把示例保存为仓库根目录下的 `demo.cpp`，然后执行：

```sh
g++ -std=c++26 -freflection -Iinclude demo.cpp -o demo
./demo
```

## 读取配置

| API | 行为 |
| --- | --- |
| `Interpreter(path)` / `Interpreter(text, false)` | 从文件或内联文本加载。文件无法读取或内联文本为空时抛出 `ezcfg::ParseError`。 |
| `loadFile(path)` / `loadSource(text)` | 切换输入。文件无法读取或内联文本为空时返回 `false`；非法词法输入仍可能抛出异常。 |
| `parse(value)` / `parse(a, b, ...)` | 依次读出一个或多个值，写入已有对象。顶层值之后可以有分号；连续的算术表达式用分号分隔。 |
| `parseExpression()` | 求值并返回 `ezcfg::ArithmeticT`，可转换为目标数值类型，也可用 `visit` 查看实际求值类型。 |
| `static_cast<bool>(input)` | `true` 表示还有未读 token。`parse` 成功不代表输入已经读完。 |

`ParseError` 提供 `file()`、`line()`、`column()` 和 `message()`。
行号和字节列号都从 1 开始；内联文本的文件名显示为 `string`。

`parse` 会原地更新聚合对象和容器。被省略且有默认成员初始化器的字段**保留当前值**，
不会重新执行初始化器；其他被省略的字段做值初始化。容器的新元素各自使用自己的默认值，
不会继承上一项。解析出错时，已读入的字段或元素可能已经更新。若只想在完全成功时替换旧配置，
请先读入新对象，并检查没有尾随输入，再替换。

### 构造非聚合类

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

- `construct<T>()` 在只有一个可访问、未删除的构造函数时推断签名，不计拷贝和移动构造。
  有默认值的尾部参数可以省略。
- 有多个候选或签名不能推断时，例如构造函数模板、可变参数和 `initializer_list`，使用
  `constructWith<T, Args...>()`。库按指定的类型与个数读参数，实际的 `T{...}` 由编译器决定。
  例如构造函数接收 `std::initializer_list<int>` 时，可用 `constructWith<T, int, int>()` 读取 `{1, 2}`。
- 可赋值且能推断构造函数的类，也可以用 `parse(T&)` 先构造再替换旧对象。
  不可赋值的类则使用返回新对象的接口。非聚合类不能使用 `.member` 指定初始化。
- 构造参数是解析器持有的临时值。结果必须拷贝或接管这些值，不能保留指向它们的引用、
  指针或视图。库会拒绝已知的借用类型（`std::reference_wrapper`、`std::span` 和
  `std::basic_string_view`），但无法判断自定义类型是否会借用。

## 语法与限制

- 聚合可以使用位置初始化或指定初始化（`.member = value`、`.member { value }`）。指定项要按
  成员声明顺序，同一层不能和位置初始化混用。嵌套列表要写完整花括号，不支持带基类的聚合。
- 支持标准整数、浮点（`float`、`double`、`long double`）、布尔、字符和字符串字面量，
  以及相邻字符串拼接、原始字符串、`//`、`/* */` 和续行。不支持 Unicode 前缀、扩展浮点类型
  和用户自定义字面量后缀。
- 表达式支持 `+`、`-`、`*`、`/`、`%`、逗号和括号。花括号初始化拒绝窄化；有符号溢出和除零
  会报错。浮点字面量下溢时可以舍入到带符号的零，溢出则报错。
- 枚举按目标类型查找。`enum class` 可写 `net::Mode::On` 或 `Mode::On`；普通枚举还可写裸枚举名
  或用外围作用域限定。前导 `::` 要求完整作用域；不解析 C++ 别名、`using` 或数字强制转换。
- 定长数组（包括 `std::array`）可以只初始化前缀，其余元素做值初始化。`char`、`signed char`、
  `unsigned char` 数组还可以使用字符串字面量。支持 `std::string`、`pair`、`vector`、`deque`、
  `list`、`forward_list`，以及有序和无序的 `set`、`map` 及其 multi 变体。

## 写出配置

`<serializer.hpp>` 中的 `ezcfg::serialize(value)` 会将受支持的标量、枚举、聚合和容器输出为
规范化的初始化文本。聚合成员按声明顺序全部写出；无序容器使用自身的迭代顺序。往返保留的是值，
不保留注释、表达式和原始排版。非有限浮点数和没有对应枚举项的值不能写出；库不提供基于构造函数的
自定义类通用序列化。

## 运行测试

在仓库根目录执行，确保 `g++` 指向 GCC 16.1 或更新版本：

```sh
cmake -S . -B build -DCMAKE_CXX_COMPILER=g++
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

独立构建测试会拉取 doctest。可用 `-DBUILD_TESTING=OFF` 跳过测试依赖，或用
`-DFETCHCONTENT_SOURCE_DIR_DOCTEST=/path/to/doctest` 指定本地的固定版本源码。
只想跑编译器数值对照测试时，执行 `ctest --test-dir build -R numeric_test --output-on-failure`。

## 许可证

[MIT](../LICENSE)
