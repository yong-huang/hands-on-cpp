# 18 · C++20 Concepts：给模板装上约束

> 自定义 HasSizeAndBegin / SizedContainer / IsNumber 三个 concept（requires 表达式含嵌套复用），concept 限定模板实测算术类型放行、string 编译拒绝；报错文案与 SFINAE 版对比落盘（constraints not satisfied 直指约束名 vs no matching function 晦涩剔除）；abbreviated 语法（IsNumber auto）参与重载决议实证。完成后可以自定义 concept 约束模板，并知道 concept 相比 SFINAE 的全部优势。

## Background

项目 17 的结尾留了一个尾巴：SFINAE 能实现"按类型性质选择实现"，但报错是一句 no matching function——调用方不知道类型哪里不满足、差在哪一步。约束藏在 enable_if 的布尔表达式里，读代码的人需要自己展开。

C++20 的 concepts 是这个问题的最终答案：约束成为一等公民——写成具名的编译期谓词，
模板签名里直接引用，违规调用时报错直指"哪个 concept 没满足"。

本实验把项目 17 的探测与限定全部用 concept 重写，并保存两种版本的报错文案对比。

## What

concept 是编译期谓词（compile-time predicate，在编译期对类型回答"是/否"的具名表达式）：
`concept HasSizeAndBegin = requires(T t) { t.size(); t.begin(); };` 声明"类型 T 必须有
size() 与 begin()"。

requires 表达式是谓词的主体：逐条列出"必须合法的表达式"，还支持类型约束（`{ t.size() }
-> std::convertible_to<std::size_t>`）与嵌套要求（`requires 其他 concept`）。

![C++20 Concepts：requires 定义 → 限定模板 → 实测放行/拒绝与报错对比](images/concepts.svg)

上图怎么读：左栏定义层，中栏应用层（concept 限定模板），右栏实测——算术类型放行（9/2.5）、
string 违规（constraints not satisfied）、abbreviated 语法的重载决议。

三张结论卡：报错对比、requires 语法、abbreviated 语法。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/core/18_concepts/images/concepts.html)
> （或本地打开 [`images/concepts.html`](images/concepts.html)）。

心智模型：把 concept 想成"给模板装上门禁系统"——SFINAE 时代是不符合条件的申请悄悄扔进
废纸篓（你永远不知道为什么被拒），concept 是门禁刷卡并显示拒绝原因（卡上写明缺哪个条件）。

失效边界：门禁只查"类型性质"，不查运行期状态——任何依赖运行期数据的判断还是要普通 if。

## When to Use

- 模板参数有类型要求（必须有某方法、必须是算术类型）：concept 限定替代 enable_if（C++20 起首选）
- 一组重载按 concept 分流：abbreviated 语法（`IsNumber auto`）参与重载决议，比 SFINAE 双函数清晰
- 写通用库的对外接口：concepts 让 API 契约显式化——调用方看签名就知道类型要求

何时不用：C++17 及以下编译环境（concept 不可用，SFINAE/if constexpr 是唯一选择）；约束条件简单到不值得具名（直接 `requires is_arithmetic_v<T>` 内联即可）。

| 手法 | 报错体验 | 代码形态 |
|:---|:---|:---|
| SFINAE（项目 17） | no matching function（晦涩） | 双函数模板 |
| if constexpr（项目 17） | 分流不出错（非法分支丢弃） | 单函数体 |
| concept 限定（本实验） | constraints not satisfied（直指） | 具名约束 + 简洁签名 |

## Quick Start

前置条件：macOS 自带 Apple clang（-std=c++20）。所有命令在本目录执行，产物落在 `build/` 与 `logs/`。
下文输出块均为节选：脚本打印的 `=====>` 步骤头与 ✅ 汇总行不再重复出现。

### 第一步：concept 限定与探测

命令 `./concepts_demo.sh demo`：

```text
concept_max(3,9)=9 concept_max(2.5,1.5)=2.5（算术类型放行）
HasSizeAndBegin: string=true int=false；SizedContainer 同判
describe(42)=number describe(string)=other（concept 限定参与重载决议）
IsNumber auto num = 42（constrained auto 变量）
```

四组断言：concept_max 对算术类型放行；HasSizeAndBegin/SizedContainer 对 string/int 的探测双向正确；abbreviated 语法 `IsNumber auto` 参与重载决议（number/other 分流）；constrained auto 变量编译期验证。

### 第二步：报错文案对比

命令 `./concepts_demo.sh violation`：

```text
  │ constrained.cpp:29:16: error: no matching function for call to 'concept_max'
  │ ./concepts.h:26:3: note: candidate template ignored: constraints not satisfied
  │ ./concepts.h:25:11: note: because 'std::string' does not satisfy 'IsNumber'
```

concept 版报错三行递进：哪行调用失败 → 哪个候选被忽略 → **因为 string 不满足
IsNumber**——约束名直接出现在报错里。

对比项目 17 的 SFINAE 版（只有一句 no matching function，候选被剔除无解释），这就是
"报错体验"的具体差异。原文在 `logs/concept_error.txt`。

`./concepts_demo.sh all` 依次跑完；查看完 `logs/` 后运行 `./concepts_demo.sh clean` 清理。

## How It Works

requires 表达式的三种子句（concepts.h）：

```cpp
template <typename T>
concept SizedContainer = requires(T t) {
    t.size();                                          // 简单要求：表达式必须合法
    { t.size() } -> std::convertible_to<std::size_t>;  // 类型要求：返回值可转换
    requires HasSizeAndBegin<T>;                       // 嵌套要求：复用其他 concept
};
```

三种子句逐条声明约束：简单要求（表达式合法即可）、类型要求（表达式结果满足某 concept）、
嵌套要求（复用具名 concept）。

全部满足才返回 true——concept 就是一份"类型能力的清单"。编译器对每次实例化逐条核对，
任何一条不满足即 "constraints not satisfied"。

abbreviated 语法的本质：`std::string describe(IsNumber auto v)` 是 `template<IsNumber T>
std::string describe(T v)` 的短写——每个 auto 形参引入一个隐式模板参数，concept 顺带成为
约束。

它参与重载决议：`describe(42)` 命中 IsNumber 版，`describe(string)` 落到兜底版（实测）。
constrained auto 变量（`IsNumber auto num = 42;`）把同一约束用在变量声明上。

## Pitfalls & Q&A

- **现象：concept 定义里写了运行期判断，期望它拦截运行期数据**。原因：concept 是编译期谓词，只能看类型与常量。解法：运行期条件用普通 if；concept 只约束"类型有没有某种能力"。
- **现象：两个 concept 限定的重载对同一类型都满足，调用报 ambiguous**。原因：concept 参与重载决议时按"更特化者胜"排序，两个互不蕴含的 concept 无从比较。解法：调整 concept 使其有蕴含关系（一个包含另一个），或用 requires 子句加区分条件。
- **现象：subsumption（蕴含）关系不理解，两个 concept 的重载决议出乎意料**。原因：`IsNumber` 蕴含于 `SizedContainer`（后者 requires 前者）时，更特化的 concept 在重载决议中优先。解法：设计 concept 层级时从宽到窄（通用 → 特化），让编译器按"最特化"排序。

**Q1：concept 与 Java/C# 的 interface 什么区别？** interface 是运行期多态（虚表分发）；
concept 是编译期约束（鸭子类型——只要"长得像"就满足，无需继承），零运行期开销。

concept 约束的是"能做什么"而非"从哪继承来"，比接口更宽松也更快。

**Q2：requires 子句与 requires 表达式什么区别？** 子句（`requires IsNumber<T> void f(T)`）
是模板上的"门槛开关"；表达式（`requires(T t) { t.size(); }`）是"检查清单"。

表达式的结果喂给子句——两者常配对出现但身份不同。

**Q3：标准库提供了哪些现成 concept？** `<concepts>` 头：integral/floating_point/arithmetic
（数值）、same_as/convertible_to（类型关系）、ranges::range（容器式）等。

自定义 concept 应优先组合标准 concept（本实验的 IsNumber 就是 is_arithmetic_v 的封装），
避免重复发明。
