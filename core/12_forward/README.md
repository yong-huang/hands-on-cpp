# 12 · 完美转发与引用折叠：手写 make_unique 风格工厂

> 手写 my_make_unique 与通用 invoke 包装器，用计数类型实测左值/右值分流、漏写 forward 的退化、折叠四规则。

> 完成后可以说清万能引用的推导规则、forward 与 move 的本质区别、emplace_back 为什么快。

## Background

写包装器（工厂、委托、日志包装）时有一道两难：形参用 `Widget w`（按值）——每个实参都要
付一次拷贝；形参用 `Widget&`——右值实参绑不上；形参用 `Widget&&`——左值实参绑不上。三种
写法都会让某一类调用变贵或直接编译失败。

C++11 的答案是两个配合的机制（合称完美转发，perfect forwarding）：万能引用（forwarding
reference，形参写作 `T&&` 且 T 被推导，能同时绑定左值与右值并"记住"对方的类别）和
`std::forward`（转交时还原记住的类别）。缺一不可：只收不转发，右值进来也退化为拷贝。

`emplace_back` 是这套机制在容器里的落地：它把实参直接转发给元素的构造函数，在容器内存上原地构造——这正是转发思想省掉中间搬运的活例子。

## What

万能引用的判定：形参类型是 `T&&` 且 T 发生推导（模板函数或 `auto&&`）——传左值时推导
T = `Widget&`，传右值时推导 T = `Widget`。

引用折叠（reference collapsing）在此合成最终类型：左值传进来 `T = Widget&`，`T&&` 折叠回
`Widget&`；右值传进来 `T = Widget`，`T&&` 保持右值引用。折叠四规则一句话：**只要出现左值
引用 &，折叠结果就是 &；全 && 才是 &&**。

![完美转发链路：万能引用记住类别，std::forward 归还类别，内层按类别落位](images/forwarding.svg)

上图怎么读：左栏两个调用方实参（左值 w、右值临时），中栏包装层——万能引用形参经折叠记住类别，但 args 是具名形参所以自己永远是左值（红线"透传实参"上方的隐患就在这）；`std::forward<Args>` 把类别归还给内层——右值路径落到移动构造（0 拷贝），左值路径落到拷贝构造（必要的一次）。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/core/12_forward/images/forwarding.html)
> （或本地打开 [`images/forwarding.html`](images/forwarding.html)）。

心智模型：万能引用是"带记录功能的转接头"——插上左值电源记左、插上右值电源记右；
`std::forward` 是"按记录转插"。

失效边界：转接头只对"正在推导的 T"生效——`Widget&&` 这种写死的右值引用没有记录功能
（它只绑右值）；且 const 实参转发后仍是 const（见项目 11 第 6 组的兜底行为）。

## When to Use

- 写工厂（`make_xxx`）、包装器（`invoke`/计时器/日志）、容器emplace类接口：形参 `T&&... args` + `std::forward`，实参类别原样透传
- 通用委托调用可调用对象：`invoke(f, args...)` 让调用方决定传值还是传引用
- 想给"可能为空"的组件做零开销抽象：空类作模板参数走 EBO（Empty Base Optimization，
  空基类优化——空类型本占 1 字节，作基类可把这 1 字节复用进对象内部，实测见项目 8）

何时不用：函数内不需要保留实参类别信息时（比如只读参数直接 `const T&`）；转发链超过一层时每层都要正确 forward，漏一层全盘退化——两层以上的转发优先考虑直接传值 + 移动（move 的成本远低于维护转发链的心智成本）。

| 形参写法 | 左值实参 | 右值实参 | 后果 |
|:---|:---|:---|:---|
| `Widget w`（按值） | 拷贝 | 移动 | 总是安全，可能多一次移动 |
| `Widget&` | ✅ | 编译不过 | 只接受左值 |
| `Widget&&` | 编译不过 | ✅ 移动 | 只接受右值 |
| `T&&`（T 推导）+ forward | 透传左值 | 透传右值 | 完美转发的完整形态 |

## Quick Start

前置条件：macOS 自带 Apple clang，无需安装。所有命令在本目录执行，产物落在 `build/`。
下文输出块均为节选：脚本打印的 `=====>` 步骤头与 ✅ 汇总行不再重复出现。

### 第一步：完美转发验收

命令 `./forwarding.sh test`：

```text
1. my_make_unique<Widget>(42)：copies=0 moves=0（原地构造）
2. invoke 左值→1 拷贝 1 移动；右值→0 拷贝 2 移动（零拷贝）
3. emplace 原地构造 0 搬运；push_back(临时) 1 次移动
ALL TESTS PASSED (5 项断言)
```

（第 2 组计数含 make_copy 的按值形参构造与返回的隐式移动——函数按值返回局部变量时，
编译器自动把它当右值返回，这是语言规则。左右值两条路径的差值才是关键：左值 1 次拷贝是
必要的——源还要用；右值 0 次拷贝是 `std::forward` 的功劳。）

整个验收跑在 ASan 下：构造/析构不配对会以泄漏报告形式暴露，✅ 行的"ASan 零报告退出"
即这一关。

第 1 组工厂全程零搬运：实参 `42` 原地构造进堆对象，`unique_ptr` 直接接管。第 3 组是转发
思想的容器级对照：`emplace_back(3)` 原地构造零搬运，`push_back(临时)` 付一次移动。

### 第二步：漏写 std::forward 的退化现场

命令 `./forwarding.sh miss`：

```text
漏写 forward：copies=1 moves=0（右值进来也退化为拷贝）
正确 forward：copies=0 moves=1（右值身份保住了）
```

万能引用收包只完成一半——args 是具名形参，**永远是左值**；不写 `std::forward`，右值实参进到内层也退化成拷贝。这就是"完美转发"四字的完整含义：万能引用负责收包，`std::forward` 负责按原始类别发货。

### 第三步：引用折叠四规则

命令 `./forwarding.sh fold`：

```text
四条折叠规则 static_assert 全部成立；万能引用对左右值各推导一次
记法：只要出现左值引用 &，折叠结果就是 &；全 && 才是 &&
```

四条 static_assert 在编译期固化折叠规则，外加万能引用推导的实证：传左值 T = `Widget&`，
传右值 T = `Widget`。`./forwarding.sh all` 依次跑完三步；完成后运行 `./forwarding.sh clean` 清理。

## How It Works

万能引用推导与折叠的配合（fold.cpp 逐条断言）：

```cpp
template <typename T>
void observe(T&&) {}        // 传左值 T = Widget&；传右值 T = Widget

using L = Widget&;
using R = Widget&&;
static_assert(std::is_same_v<L&,  Widget&>);    // & &   → &
static_assert(std::is_same_v<L&&, Widget&>);    // & &&  → &
static_assert(std::is_same_v<R&,  Widget&>);    // && &  → &
static_assert(std::is_same_v<R&&, Widget&&>);   // && && → &&
```

推导结果落进形参 `T&&` 时发生折叠：传左值 → `Widget& &&` 折叠回 `Widget&`（记住左值）；
传右值 → `Widget &&` 保持右值引用（记住右值）。

"记住"的物理载体就是 T 的推导结果——`std::forward<Args>` 按同样的折叠规则把类别还原
给内层。

`std::forward<T>` 与 `std::move` 的一字之差（项目 11 的延伸）：`move` 无条件转成右值引用
（"我的资源可以交出去"）；`forward<T>` **有条件**——T 推导为左值引用时保持左值，推导为
非引用时产出右值引用（移交）。

所以 forward 必须显式写模板参数 `std::forward<Args>(args)`——它要从 Args 的推导结果读出
"当初是什么类别"，这与 move 的无脑转换有本质区别。

## Pitfalls & Q&A

- **现象：包装器收了 `T&&...`，容器里却全是拷贝**。实测：漏写 forward 时右值实参 copies=1。原因：args 是具名形参，内层看到的是左值。解法：内层使用处一律 `std::forward<Args>(args)...`（引用折叠保证 const 实参也安全）。
- **现象：`Widget&& x = ...; f(x);` 走了拷贝重载，以为 auto&&/右值引用会"保存右值身份"**。实测口径同项目 11 第 7 组：具名即左值。解法：再包一层时对具名变量显式 `std::move(x)` 或转发用 `std::forward<Widget&&>(x)`。
- **现象：模板函数里 `T&&` 有时表现像万能引用、有时像普通右值引用**。原因：判据是
  "T 是否被推导"——`template<class T> void f(T&&)` 是万能引用；`std::vector<T>&&` 这类
  "已经写死的右值引用"不是（T 来自外层），传左值会编译失败。解法：看到 `X&&` 先问
  "T 是这里推导的吗"。

**Q1：引用折叠什么时候发生？** 只在"引用的引用"被合成时：模板推导、typedef/using 别名、decltype 三处。语言本来禁止声明引用的引用，折叠规则让这些间接合成合法——四规则里三条都折成左值引用，这就是"左值扩散性"的由来。

**Q2：emplace_back 为什么比 push_back 快？** 实测第 3 组：`emplace_back(3)` 原地构造
0 拷贝 0 移动，`push_back(Widget(3))` 先构造临时再付 1 次移动。

emplace 的参数包 `Args&&...` 就是一个内嵌的完美转发器。

**Q3：`decltype(auto)` 和 `auto&&` 返回值有什么讲究？** `invoke` 用 `decltype(auto)` 返回——
原样保留内层表达式的值类别（返回引用就不产生拷贝）；写 `auto` 会把引用剥掉多一次拷贝。

注意：返回局部变量的 `decltype(auto)` 可能返回悬空引用（返回语句写
`return std::forward<...>(local)` 是坑），局部变量按值返回最安全。
