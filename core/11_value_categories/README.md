# 11 · 值类别与 std::move 的本质

> 三重载绑定实验：10 组表达式先写预测再编译对答案（10/10 命中，含"具名右值引用本身是左值"这个最反直觉的组）；手写一行版 my_move 并用 static_assert 证明与 std::move 类型级一致。完成后可以准确预测任何表达式绑定哪个重载，并用一句话说清 std::move 到底做了什么。

## Background

写 `f(x)` 时编译器要在 `f(T&)`、`f(const T&)`、`f(T&&)` 之间选一个——选谁取决于 x 的**值类别**（value category，表达式"是左值还是右值"的分类）。选错预期，移动语义就静默失效：对象被深拷贝而你以为它在移动。

直觉"变量是左值、字面量是右值"只对了一半。真正的坑：一个声明为 `T&&` 的**变量**，它自己却是左值——`f(rr)` 绑定 `f(T&)` 而不是 `f(T&&)`。这一条解释了"为什么我明明 move 了却没有移动"的绝大多数案例。

std::move 的本质也由此讲清：它是 `static_cast<T&&>(x)` 的一行语法糖，把表达式**标记**成
右值，不搬任何字节；真正搬资源的是移动构造函数（[docs/cpp.md](../../docs/cpp.md) 项目 6）。

本项目用 10 组绑定实验和一行手写实现把这两件事钉死。

## What

值类别三分法：

- 左值（lvalue）：可取地址、具名、有身份
- 纯右值（prvalue）：字面量、临时对象、按值返回的表达式
- 将亡值（xvalue）：被 `std::move` 标记的表达式

后两者合称右值——"可以被安全掏空"的表达式。右值引用（`T&&`）是绑定右值的引用类型；但
**变量名永远是左值**，哪怕它声明为右值引用。

![std::move 的本质：表达式侧的标签经转换产出 T&&，重载决议选中移动构造](images/value_categories.svg)

上图怎么读：左栏三个表达式产生各自的值类别；中间的 std::move 把左值标记成"将亡"，产出
`T&&` 标签；右侧标签被重载决议选中后落到移动构造——资源搬运发生在那里，不发生在 move 里。
三张结论卡是 10 组实测口诀、move 的本质、const 兜底行为（实测第 6 组）。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/core/11_value_categories/images/value_categories.html)
> （或本地打开 [`images/value_categories.html`](images/value_categories.html)）。

心智模型：把值类别想成快递的"取件方式"——左值是"来店里取"（东西稳定在货架上），右值是
"上门取件"（这单送完就没了，爱怎么打包怎么打包）；`std::move` 只是下单时勾选"上门取件"
的那个复选框，它不打包任何东西，打包的是移动构造函数。

失效边界：勾了上门取件不代表一定上门——`const` 对象勾了也只走拷贝路径（实测第 6 组），
因为从 const 里"掏空"会破坏它的只读承诺。

## When to Use

- 传递"不再需要"的对象给容器或函数：`std::move(obj)` 让 vector 走移动（项目 6 实测的扩容行为由此触发）
- 写转发层（工厂、包装器）：形参用 `T&&` 接，内部 `std::move` 或 `std::forward` 传出（后者见项目 12）
- 判断"这段代码会发生移动还是拷贝"：套用三重载实验的判定口诀先预测，再实测

何时不用：对还要继续使用的对象 move（move 后源是"有效但未指定"状态，项目 6 实测过）；对 const 对象 move（静默退化为拷贝，第 6 组实测）；对返回值 move（`return local;` 编译器已做最优处理，手动 move 反而抑制 NRVO）。

| 表达式 | 值类别 | 绑定重载 |
|:---|:---|:---|
| 具名变量 `p` | 左值 | `f(Probe&)` |
| `std::move(p)` | 将亡值 | `f(Probe&&)` |
| 临时 `Probe("x")` / `p + p` / `make()` | 纯右值 | `f(Probe&&)` |
| const 变量 `cp` / `std::move(cp)` | const 左值 / const 右值 | 都走 `f(const Probe&)` |
| 具名右值引用 `rr` | **左值** | `f(Probe&)` |

## Quick Start

前置条件：macOS 自带 Apple clang，无需安装。所有命令在本目录执行，产物落在 `build/`。

### 第一步：10 组绑定实验

命令 `./move_semantics.sh bind`：

```text
1  p                        → f(Probe&)        命中
2  std::move(p)             → f(Probe&&)       命中
3  Probe("临时")          → f(Probe&&)       命中
4  p + p                    → f(Probe&&)       命中
5  cp                       → f(const Probe&)  命中
6  std::move(cp)            → f(const Probe&)  命中
7  rr                       → f(Probe&)        命中
8  std::move(rr)            → f(Probe&&)       命中
9  make()                   → f(Probe&&)       命中
10 Probe("a").tag.size() ? Probe("b") : Probe("c") → f(Probe&&)       命中
命中 10/10
```

（脚本断言 10/10，任何一组意外即退出失败。）每组源码旁注释写明判定理由；第 6 组是 const 右值兜底——无 `const&&` 重载时退绑 `const Probe&`；第 7 组是全篇最反直觉的一组。

### 第二步：手写 my_move 与具名右值引用

命令 `./move_semantics.sh mymove`：

```text
g(int&)——绑定到了左值
g(int&&)——绑定到了右值
结论：右值引用是'声明为右值引用的左值变量'
rr = 100（临时对象的生命周期被引用延长）
```

my_move.h 的全部 static_assert 在编译期生效：`decltype(std::move(a))` 与
`decltype(my_move(a))` 同为 `S&&`——一行 `static_cast<std::remove_reference_t<T>&&>(t)`
就是 std::move 的全部。

named_rref.cpp 用 `decltype((rr))` 证明具名右值引用是左值，并实测它延长了临时对象的生命周期。

`./move_semantics.sh all` 依次跑完两步；完成后运行 `./move_semantics.sh clean` 清理。

## How It Works

std::move 的完整实现（my_move.h 全文核心）：

```cpp
template <typename T>
constexpr std::remove_reference_t<T>&& my_move(T&& t) noexcept {
    return static_cast<std::remove_reference_t<T>&&>(t);
}
```

三个部件：`T&&` 是万能引用（能同时接左值与右值，推导规则见 [docs/cpp.md](../../docs/cpp.md) 项目 12）；`remove_reference_t` 剥掉实参的引用
得到裸类型 `T`；`static_cast<T&&>` 产出右值引用。move 全程没有"搬运"二字对应的任何代码。

重载决议为什么选 `f(Probe&&)`：三个重载按实参的值类别竞争。

右值实参对 `Probe&&` 精确匹配、对 `Probe&` 不可行——精确匹配胜出。左值实参对 `Probe&`
精确匹配，直接胜出——这就是"具名右值引用是左值"在重载层面的后果（第 7 组实测）。

具名右值引用的两重身份（named_rref.cpp）：声明层面它是 `int&&`（`decltype(rr)` 实证）；
表达式层面它是左值（`decltype((rr))` 给出 `int&`——表达式带括号后 decltype 落到值类别视角）。

运行期它真实持有对象（`rr = 100` 实测，临时对象生命周期被引用延长到 rr 的作用域结束）。

## Pitfalls & Q&A

- **现象：`std::move(obj)` 之后继续读 obj 的内容，拿到"莫名其妙"的值**。原因：move 只是标记，真正的搬运发生在移动构造里；源对象随后进入"有效但未指定"状态（项目 6 实测：本实现置空，标准类型无承诺）。解法：move 后只赋新值或销毁，不读。
- **现象：对 const 对象 move，性能没有变化**。实测：第 6 组走 `f(const Probe&)`。原因：move 产出 const 右值，绑不上 `T&&`（会破坏 const 承诺），退绑 const 左值重载 → 拷贝。解法：要移动的数据成员别声明 const；容器元素的 const 由容器管理。
- **现象：`auto&& rr = f();` 之后 `g(rr)` 走了左值重载，误以为 auto&& 保存了右值身份**。实测：第 7 组。原因：rr 是变量，变量名是左值——右值身份只在绑定瞬间起作用。解法：转发时显式 `std::move(rr)` 或 `std::forward`（项目 12）。

**Q1：左值和右值的本质区别是什么？** 一句话：能不能取地址、有没有身份。左值有身份（可多次到达同一对象），右值即将销毁（掏空安全）。严格说 C++11 把右值细分为纯右值与将亡值，但日常判定"具名即左值、临时/被 move 即右值"已覆盖全部实测场景。

**Q2：`std::move` 为什么能接受左值也能接受右值？** 形参是万能引用 `T&&`（左值传入推导 `T=T&`，右值传入 `T=T`），两种都能接住；引用折叠保证两种情况最终都产出右值引用。这是项目 12 完美转发的地基。

**Q3：`rr = 100` 为什么合法？赋给了谁？** 右值引用绑定了字面量 42 的临时对象，并把该临时对象的生命周期延长到 rr 的作用域结束（实测打印 100）。`rr = 100` 写的就是这个被延长的临时——右值引用不是"只读的右值视图"，是可用的变量。
