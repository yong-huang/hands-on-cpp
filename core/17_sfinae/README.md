# 17 · SFINAE、type traits 与 if constexpr

> 用 std::void_t 写 has_serialize&lt;T&gt; 编译期探测"这个类型有没有 serialize 方法"；同一段分流逻辑写两遍（SFINAE 双函数 vs if constexpr 单函数），实测"未选中分支可含对该类型非法的代码"——WithSerialize 的 else 分支引用了不存在的 t.v，普通 if 编译不过，if constexpr 直接丢弃；enable_if 限定仅算术类型可调用（传 string 编译拒绝，报错落盘）。完成后可以读标准库源码里的 SFINAE 手法，并知道什么时候换 if constexpr。

## Background

想写一个通用 dump 函数："类型有 serialize 方法就调它，没有就输出原始字段"。

普通 if 解决不了——Plain 类型没有 serialize 成员，`t.serialize()` 这行代码无论运行期
走不走都必须编译。

C++11 的答案是把"选择哪个函数"从运行期挪到编译期：SFINAE（Substitution Failure Is Not
An Error，替换失败不是错误）——模板实参替换时如果某处类型算不出来，这个重载从候选里
悄悄消失，配对的另一个重载接住调用。

规则巧妙但写法晦涩：一个功能要拆成两个互斥的函数模板。

C++17 的 if constexpr 把分流收回一个函数体：条件在编译期判定，未选中的分支直接丢弃
（连里面的非法代码都不编译）。

本实验两版并写，让"未选中分支可含非法代码"成为可实测的断言。

## What

SFINAE 是模板实参替换的容错规则：替换中出现非法类型时该候选重载出局而非报错。

利用这条规则，`enable_if_t<条件, 返回类型>` 让函数只在条件成立时存在——两个互斥的
enable_if 就构成编译期 if/else。探测手段是 std::void_t（详见 How It Works）。

![按类型分流的三代演进：void_t 探测 → SFINAE 双函数 → if constexpr 单函数](images/traits.svg)

上图怎么读：左栏探测层（has_serialize 编译期产出 true/false），中栏分流层（SFINAE 与
if constexpr 两种实现），右栏实测两类型。

WithSerialize 走 serialize 分支——其 else 分支含非法代码但被丢弃，编译通过就是证据；
Plain 走 plain 分支（实测 plain:14）。三张结论卡：SFINAE 原理、if constexpr 优势、
enable_if 限定实测。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/core/17_sfinae/images/traits.html)
> （或本地打开 [`images/traits.html`](images/traits.html)）。

心智模型：把 SFINAE 想成"招聘时的海选"——条件不符的候选人悄悄出局（不算错误），剩下能干活的上岗；if constexpr 则是"先测评再派岗"——编译期就定好谁上岗，没被派的人连工牌都不做。失效边界：SFINAE 只作用于"实参替换阶段的失败"——函数体内的错误它管不了，那要等 if constexpr。

## When to Use

- 探测"类型有没有某成员/某嵌套类型"：void_t + 偏特化（标准库大量使用此手法）
- 按类型性质限制模板：enable_if_t&lt;is_arithmetic_v&lt;T&gt;&gt; 限定仅算术类型（违规者编译期报错）
- 模板内按类型性质走不同实现：if constexpr（C++17 起首选，取代大部分 SFINAE）

何时不用：运行期才知道的条件（类型性质全部是编译期事实，运行期条件用普通 if）；C++14 及以下没有 if constexpr，SFINAE 是唯一选择。

| 手法 | 代码形态 | 未选中分支 |
|:---|:---|:---|
| SFINAE 双函数 | 两个 enable_if 互斥函数模板 | 各自编译（都必须合法） |
| 标签分发 | 两个具名实现 + tag 选择 | 同 SFINAE |
| if constexpr | 一个函数体内编译期 if | 直接丢弃（可含非法代码） |

## Quick Start

前置条件：macOS 自带 Apple clang，无需安装。所有命令在本目录执行，产物落在 `build/` 与 `logs/`。
下文输出块均为节选：脚本打印的 `=====>` 步骤头与 ✅ 汇总行不再重复出现。

### 第一步：三写法对照与非法分支实验

命令 `./traits.sh detect`：

```text
SFINAE       dump(w)=WithSerialize<42> dump(p)=plain:7
if constexpr dump2(w)=WithSerialize<42> dump2(p)=plain:14
断言通过：未选中分支可含非法代码（WithSerialize 编译 dump2 时 else 分支直接丢弃）
```

dump2 对 Plain 输出 plain:14（乘 2）证明走的是 else 分支；对 WithSerialize 走 serialize
分支。

它的 else 分支引用了 Plain 才有的 t.v——若是普通 if 编译不过，if constexpr 直接丢弃未
选中分支。r2 与 r4 的差值演示了两个独立函数体可以有不同实现。

### 第二步：enable_if 限定

命令 `./traits.sh detect`（同一命令的第二小节）：

```text
  │ only_number.cpp:15:14: error: no matching function for call to 'only_number'
only_number(21)=42 only_number(1.5)=3.0（算术类型放行）
```

传 std::string 编译拒绝（报错原文在 `logs/enable_if_error.txt`：no matching function），
算术类型放行——enable_if 把"类型约束"提前到编译期。

`./traits.sh all` 依次跑完；查看完 `logs/` 后运行 `./traits.sh clean` 清理。

## How It Works

void_t 探测的机制（detect.h 全文只有两个结构体）：

```cpp
template <typename T, typename = void>          // 主模板：默认 false
struct has_serialize : std::false_type {};

template <typename T>                            // 偏特化：Blob 合法时匹配
struct has_serialize<T, std::void_t<decltype(std::declval<T&>().serialize())>>
    : std::true_type {};
```

替换顺序决定结果：编译器尝试用 `decltype(declval<T&>().serialize())` 匹配第二个参数。

T 有 serialize 成员时该表达式合法，void_t 把它洗成 void，偏特化命中（true）；没有时替换
失败，SFINAE 把偏特化从候选里去掉，主模板兜底（false）。`declval<T&>()` 是"假装有个 T
对象"的编译期技巧（只能用于不求值语境）。

if constexpr 的丢弃语义：条件是编译期常量表达式，未选中分支不参与编译——分支里的代码
可以为"仅另一种类型合法"的成员。

这把 SFINAE 时代的"每个分支一个函数"合并回一个函数体，且报错直指条件本身。enable_if
的限定则是 SFINAE 最经典的用法：T 非算术类型时"返回类型替换失败"，整个重载出局——
违规调用因此是 no matching function 而非运行期断言。

## Pitfalls & Q&A

- **现象：给 dump2 写了 if/else 分支，对不支持的类型编译失败**。原因：普通 if 的两个分支都要编译。解法：编译期条件一律 if constexpr；它与普通 if 的区别就是"未选中分支存不存在"。
- **现象：has_serialize 对"函数存在但不可访问"的类型也报 true**。原因：替换阶段只做类型检查，访问权限是后置检查。解法：接受这个语义（标准库探测同样如此）；需要精确语义时用 requires 表达式（项目 18）。
- **现象：SFINAE 代码报"no matching member function"而不是悄悄出局**。原因：SFINAE 只容忍"直接推导语境"的失败——函数体内部的错误不豁免。解法：把类型计算挪到返回类型或默认模板参数位置（SFINAE 生效区），或改用 if constexpr。

**Q1：SFINAE 这个缩写怎么读？** "SFI-NAY"。四个词各自承重：Substitution（替换模板形参）
Failure（失败）Is Not An Error（不算错误）。

它本来是标准里的一句规则，被库作者开发成了整套编译期分发技术——C++17 的 if constexpr
与 C++20 的 concepts（项目 18）都是为了消灭手写 SFINAE。

**Q2：void_t 为什么能探测成员？** `std::void_t<A>` 定义为 `void`——无论 A 是什么都变成
void。关键在替换时机：A 算不出来时 SFINAE 出局（匹配主模板）；算得出来时偏特化更优
（命中 true）。探测的"副作用"发生在类型计算阶段，结果只是个 void。

**Q3：标准库自己用哪一代？** 三代并存：老代码是 SFINAE；C++17 起新代码用 if constexpr；
C++20 起对外接口用 concepts（报错更友好）。

读源码时三套都要认识——本项目 17/18 就是按这个演进线安排的。
