# easy_config

[![Ubuntu](https://github.com/incloon/easy_config/actions/workflows/ubuntu-unit.yml/badge.svg?branch=main)](https://github.com/incloon/easy_config/actions/workflows/ubuntu-unit.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](../LICENSE)
[![C++26](https://img.shields.io/badge/C%2B%2B-26-00599C.svg)](https://en.cppreference.com/w/cpp/26)
[![GCC 16.1+](https://img.shields.io/badge/GCC-16.1%2B%20--freflection-brightgreen.svg)](https://gcc.gnu.org/gcc-16/changes.html)
[![Header-only](https://img.shields.io/badge/header--only-yes-brightgreen.svg)](../include/)

中文 | [English](../README.md)

`easy_config` 是一个 **C++26 静态反射** 库，支持在运行时将聚合初始化语法解析到自定义结构体中。利用 **C++26 P2996 静态反射**（`^^T`、`nonstatic_data_members_of`、`identifier_of`、`[:member:]`、`template for`）完全消除外部代码生成——无需单独的编译器可执行文件、无需生成的 `.cpp` 文件、无需 CMake 代码生成管线。

> **编译器**：需要 GCC 16.1+，并启用 `-std=c++26 -freflection`。MSVC / Apple Clang 目前没有 P2996。GitHub Actions 使用官方 `gcc:16` 镜像；托管的 Ubuntu runner 目前只有 GCC 15，编不过本库。
>
> `std::meta::nonstatic_data_members_of` 返回 `std::vector<std::meta::info>`，不能作为运行时 `constexpr` 变量保存。成员名通过 `std::define_static_string` 固化到静态存储后再在运行时使用。

---

## 简单示例

对于下面用户定义的结构体文件 `str.h`

```c++
#pragma once
#include <string>
#include <vector>
struct Str
{
    char c;
    int i;
    float f;
    std::string str;
    ::std::vector<int> v;
};
```

`easy_config` 可以将以下聚合初始化读入结构体

```c++
//Str str =
{
    .c='\t',
    .i = (3u + 3) / 2,
    .f = 3333.e-3,
    .str = "this" " is string",
    .v = {1, 2, 3,},
};//结尾的分号可以省略
```

假设上面的内容保存在文件 `ini.txt` 中：

```c++
#include <str.h>
#include <interpreter.hpp>

int main()
{
    ezcfg::Interpreter itp("ini.txt");
    Str str;
    itp.parse(str);
}
```

就这么简单——**无需代码生成步骤**。

---

## 快速配置

本库是纯头文件库：

```cmake
add_subdirectory(third/easy_config)
target_link_libraries(your_target PRIVATE ezcfg::ezcfg)
```

`ezcfg::ezcfg` 会带上 include 路径、`cxx_std_26` 和 `-freflection`。

## 序列化

```cpp
#include <serializer.hpp>

auto text = ezcfg::serialize(str);
Str restored{};
ezcfg::Interpreter input(text, false);
input.parse(restored);
```

`serialize` 把支持的类型写成 C++ 风格初始化文本，聚合成员按声明顺序全部写出。
往返保留值，不保留原文注释或排版；无序容器使用自身的迭代顺序。
非有限浮点数和没有对应枚举项的值会抛出 `std::domain_error`；不支持带基类的聚合。

---

## API

```c++
class Interpreter
{
public:
    Interpreter();
    Interpreter(const std::string& str, bool is_file = true); // (1)

    bool loadFile(const std::string& file);                   // (2)
    bool loadSource(const std::string& source);               // (3)

    template<typename T, typename... TS>
    void parse(T& data, TS&... datas);                        // (4)

    ArithmeticT parseExpression();                            // (5)

    explicit operator bool() const;
};
```

| 方法 | 描述 |
|------|------|
| (1) | 构造时加载文件名或内联源字符串；文件打不开抛 `ParseError` |
| (2)(3) | 运行时切换解析源；失败返回 `false` |
| (4) | 批量解析结构化数据到结构体/容器 |
| (5) | 解析并求值算术表达式 |

### 构造非聚合类

对 `{8080}` 这样的输入，如果除拷贝和移动构造外，只有一个可访问且未删除的
构造函数，可以用 `input.construct<Port>()` 读出一个新的 `Port`。参数按声明顺序
解析，末尾有默认值的参数可以省略。

有多个构造函数时，用 `input.constructWith<Port, int>()` 显式指定参数类型。
库按这些类型读取参数，再由 C++ 执行直接列表初始化。构造函数模板和
`std::initializer_list` 重载等无法自动确定参数类型或个数的情况也用此入口。

非聚合类不接受 `{.value = 8080}`。`parse(T&)` 会先构造，再赋值替换旧对象；
不可赋值时请用返回新对象的构造接口。
库不会绕过访问控制或写入私有成员。

---

## 语法支持

输入是 **C++ 花括号初始化的子集**，在运行时解析：

- 指定初始化器，按**声明顺序**（`.member = value` 或 `.member { value }`）
- 位置初始化（`{1, 2, 3}`）
- 省略的成员：有默认成员初始化器则保留；否则值初始化
- 布尔、整数、浮点数字面量
- 字符和字符串字面量（不含 Unicode 前缀）
- 注释（`//`、`/* */`）和行续接（`\`）
- 算术：`+`、`-`、`*`、`/`、`%`、`,`、`()`
  表达式按 C++ 规则执行标准整数类型和 `float`、`double`、`long double` 的提升和运算。
  花括号初始化拒绝窄化；非法数字、除零和有符号溢出等会抛出 `ParseError`。
  不支持扩展浮点和用户自定义字面量后缀。
- 嵌套聚合和下列 STL 容器
- 数组可以只写前缀；其余元素值初始化
- `char` / `signed char` / `unsigned char` 数组可用字符串字面量
- 允许尾逗号；结尾 `}` 后的分号可省略

- 支持普通枚举和 `enum class`：后者可写 `Mode::On` 或 `net::Mode::On`；
  普通枚举也可写 `On` 或其外围作用域中的 `net::On`。加前导 `::` 时必须写完整作用域。
  枚举查找以目标类型为准，不解析 C++ 别名、`using` 声明或数字强制转换。

其他不支持的类型会报错，不会当作聚合处理。

### 与 C++ 仍不同的地方

这些是解析器范围选择，不是旧 codegen 留下的限制：

1. **不做花括号省略。** 嵌套数组/结构体需要显式括号（`{{1,2},{3,4}}`，不能写成 `{1,2,3,4}`）。
2. 同一列表不能混用指定初始化和位置初始化（与 C++20 相同）。
3. `std::array<T, N>` 按定长数组解析，不走实现里的数据成员名。

支持的容器：`vector`、`deque`、`list`、`forward_list`、`set`、`map`、`unordered_set`、`unordered_map`、`array`、`pair`（以及对应的 multi / unordered 变体）。

---

## 实现原理

`easy_config` 使用 P2996 在编译时遍历结构体成员：

```c++
template <class T>
    requires (std::is_class_v<T> && std::is_aggregate_v<T>)
void parserDispatcher(T& data) {
    constexpr auto n = std::meta::nonstatic_data_members_of(
        ^^T, std::meta::access_context::unprivileged()).size();
    // template for (constexpr auto I : indices) {
    //     parserDispatcher(data.[:nth_member<T, I>():]);
    // }
}
```

这取代了之前独立的 `compiler` 可执行文件和 CMake 代码生成管线。

---

## 错误处理

```c++
class ParseError : public std::runtime_error {
    // what() 返回 "文件:行:列: 错误: 消息"
    const std::string& file() const noexcept;
    size_t line() const noexcept;
    size_t column() const noexcept;
};
```

---

## 许可证

[MIT](../LICENSE)
