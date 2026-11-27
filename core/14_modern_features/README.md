# 14 · 现代语言特性包：auto/decltype/constexpr/nullptr/enum class

> 12 组 auto/decltype 推导题先预测再让 static_assert 裁决（含 decltype((x)) 加括号变引用的经典陷阱）；constexpr 的 fib 编译期算完拿去当数组大小与模板实参，去掉 constexpr 同文件直接编译失败的对照；C++11/14 小特性合集（nullptr 精确重载、enum class 强类型、泛型 lambda）。完成后可以说清 auto 与 decltype 的推导分工，以及 constexpr 为什么让"编译期计算"可验证。

## Background

写模板与容器代码时，类型名动辄三行长：`std::vector<...>::iterator` 手写一遍就够呛。
C++98 的答案是用 typedef 起别名——别名要手写类型，迭代器换一层嵌套就得重写。

C++11 的答案是让编译器替你算类型：auto 从初始化式推导（规则与模板推导完全相同），
decltype 从表达式取类型（保留引用与 const）。

配套的 constexpr 把"编译期算"变成普通函数语法——结果能当数组大小、模板实参，编译器
还替你验证它真的在编译期完成。

C++11/14 还有一批小特性补齐语言安全：nullptr 消除 NULL 的整型歧义、enum class 消除枚举的隐式漏出、泛型 lambda 让"同一段行为吃多种类型"不需要写模板。本实验用断言把这些钉死。

## What

auto 的规则与模板推导一致：去引用、去顶层 const——`auto a = cx;`（cx 是 const int）得到
int，拷贝本来就是新对象；`auto a = &cx;` 得到 `const int*`（底层 const 属于被指对象，
要保留）。

decltype 的规则分两支：`decltype(变量名)` 原样保留声明类型（引用、const、数组都不动）；
`decltype(表达式)` 按值类别——左值表达式得到 `T&`。

![auto/decltype 推导规则与 constexpr 编译期计算：12 组断言与两栖函数](images/modern_features.svg)

上图怎么读：左栏推导规则三件套，中栏 constexpr 的两栖性质（编译期 fib → 结果可做数组
大小与模板实参，去掉则编译拒绝——对照实验实测），右栏 C++11/14 合集。三张结论卡：口诀、
双面性、小特性清单。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/core/14_modern_features/images/modern_features.html)
> （或本地打开 [`images/modern_features.html`](images/modern_features.html)）。

心智模型：auto 是"抄模板老师的作业"——模板形参 T 怎么从实参推导，auto 就怎么从初始化式
推导（去引用、去顶层 const）；decltype(变量名) 是"查户口"——声明时是什么类型就报什么。

失效边界：decltype((x)) 带了括号就不再是"查变量名的户口"，而是"问这个表达式"——左值
表达式报 `int&`，这就是 12 组里最经典的陷阱题。

## When to Use

- 迭代器/模板返回类型太长：auto（range-for 的循环变量、lambda 存储几乎只用 auto）
- 需要保留引用与 const 的转发场景：`decltype(auto)`（项目 12 的 invoke 返回）
- 编译期查表、模板实参、数组大小：constexpr 函数（比宏与模板特化技巧可读一个量级）
- 消除隐式转换歧义：nullptr 替代 NULL，enum class 替代 enum

何时不用：auto 用在"类型就是语义"的场合会伤可读性（`auto result = calc();` 读不出类型）；decltype 的表达式形式只在转发与元编程代码里出现，业务代码少见；constexpr 只用于真需要编译期结果的函数——普通运行期函数加 constexpr 没有收益。

| 写法 | 得到 | 实测组 |
|:---|:---|:---|
| `auto a = cx;`（const int） | `int` | 组 1 |
| `auto a = arr;`（int[5]） | `int*`（退化） | 组 4 |
| `decltype(cx)` | `const int` | 组 7 |
| `decltype((x))` | `int&`（陷阱） | 组 11 |
| `decltype(x + 0)` | `int`（纯右值） | 组 12 |

## Quick Start

前置条件：macOS 自带 Apple clang，无需安装。所有命令在本目录执行，产物落在 `build/` 与 `logs/`。
下文输出块均为节选：脚本打印的 `=====>` 步骤头与 ✅ 汇总行不再重复出现。

### 第一步：12 组推导题

命令 `./modern_features.sh deduction`：

```text
12 组推导全部编译期验证通过（本文件能编译 = 12 条 static_assert 成立）
口诀：auto 学模板（去引用去顶层 const），decltype(变量) 原样保留，
      decltype((x)) 是表达式——左值加引用，右值保持。
第 11 组是经典陷阱：decltype(x) 是 int，decltype((x)) 是 int&。
```

12 条 static_assert 全部写在源码里——文件能编译就是全部推导正确的证明。

建议做法：先自己写预测，再对照 deduction.cpp 的断言，命中率如实记录。

### 第二步：constexpr 编译期计算与对照

命令 `./modern_features.sh constexpr`：

```text
fib(20)=6765（编译期）fib(10)=55 数组大小=56
数组与模板实参都用了编译期结果——把 fib 改成非 constexpr 会直接编译失败
运行期 fib(0)=0（同一函数两栖）
  │ build/not_constexpr.cpp:14:15: error: static assertion expression is not an integral constant expression
```

constexpr 的 fib 用 C++14 允许的循环写法，编译期结果直接喂给 `int table[56]` 与模板实参——
这些位置只接受编译期常量，constexpr 是唯一体面的入口。

对照实验：同文件把 constexpr 去掉，`static_assert` 处立刻编译失败（报错原文在
`logs/not_constexpr_error.txt`）——"真的在编译期完成"是编译器可验证的事实，不是口头承诺。

### 第三步：C++11/14 小特性合集

命令 `./modern_features.sh misc`：

```text
nullptr 精确匹配指针重载；0 会被当成 int（NULL 的历史坑）
enum class：Green=1（需显式转换，无隐式漏出）
range-for：timeout=31,31（默认 30+1）
泛型 lambda：sized(vi)=3 sized(s)=5（同一模板对不同类型）
```

四个小特性各一例：nullptr 与 0 在重载里的不同选择（NULL 的历史坑）；enum class 的强类型
（隐式转 int 编译不过）；类内成员初始化 + range-for；泛型 lambda 同一函数体吃 vector 与
string。

`./modern_features.sh all` 依次跑完三步；查看完 `logs/` 后运行 `./modern_features.sh clean`
清理。

## How It Works

auto 推导与模板推导的同一性：`auto a = expr;` 等价于 `template<class T> void f(T); f(expr);`
里 T 的推导结果——传 `const int` 左值得 int（拷贝剥掉 const），传数组得指针（退化）。

传 `const int*` 得 `const int*`（底层 const 属于被指对象，跟着走）。这正是"auto 学模板"
口诀的全部内容，12 组里的 1-5 组逐条对应。

decltype 的两分支规则：`decltype(变量名)` 走"id 表达式"特殊规则——原样给出声明类型
（组 6-10：引用、const、数组全保留）；`decltype(其他表达式)` 按值类别——左值给 `T&`、
纯右值给 `T`。

`(x)` 是一个表达式而非变量名，所以 `decltype((x))` 报左值引用——组 11 的陷阱就在这一层
括号上。

constexpr 函数的编译期契约：全部实参是编译期常量时，编译器必须能在编译期算出结果
（结果用于数组大小/模板实参/static_assert 时无法推脱）；任何实参是运行期值时退化为
普通函数。

两栖性质让同一份代码同时服务编译期查表与运行期计算——对照实验证明了这个契约的硬度：
去掉 constexpr，static_assert 位置直接编译失败。

## Pitfalls & Q&A

- **现象：`decltype((x))` 与 `decltype(x)` 结果不同，转发代码里写错导致意外引用**。实测：组 11 是 `int&`，组 6 是 `int`。原因：加括号后 x 从"变量名"变成"表达式"，decltype 落到值类别规则。解法：转发代码统一写 `decltype(auto)`（项目 12 的 invoke）并理解它等价于 `decltype((expr))`；写推导题时先数括号。
- **现象：constexpr 函数在运行期也能调，以为它"只能在编译期"**。实测：fib 接收 std::scanf 的运行期 n 照常工作。原因：constexpr 是"可以"在编译期求值，不是"必须"。解法：要强制编译期就用 constexpr 变量承接结果或放 static_assert；运行期路径无需干预。
- **现象：`enum class` 与整数比较编译不过，觉得麻烦想退回 enum**。实测：隐式转换被禁止，static_cast 显式转换可行。原因：强类型消除的正是"不小心把 Green 当 1 用"这类错误。解法：需要算术时显式 static_cast；需要当位标志时给 enum class 重载位运算符。

**Q1：`auto` 推导丢顶层 const，但 `auto a = cx` 后改 a 不犯法吗？** 不犯法且合理：a 是 cx 的
新拷贝，改拷贝不影响 cx，丢失的只是"a 也是 const"这个属性。

要保留写 `const auto a = cx;`（显式加回顶层 const）。底层 const（如 `const int*`）不会被丢，
因为它约束的是被指对象。

**Q2：constexpr 与 const 的区别一句话？** const 是"运行期只读"（值可以运行期才算），
constexpr 是"编译期已知"（值必须在编译期算出）。

const 变量只有用常量表达式初始化时才能当数组大小，constexpr 变量天然可以。constexpr
函数是"可编译期求值的函数"，const 不能修饰这种行为。

**Q3：为什么 nullptr 比 NULL 好？** NULL 在 C++ 里通常是字面量 0——重载 `f(const char*)` 与
`f(int)` 时，传 NULL 会精确匹配 `f(int)`（整型提升），传 nullptr 精确匹配指针版本。

nullptr 有独立类型 `std::nullptr_t`，misc.cpp 实测了这个分岔。
