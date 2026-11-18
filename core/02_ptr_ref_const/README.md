# 02 · 指针、引用与 const：一个对象的三种到达方式

> 用一个 int 对象串起指针、引用与 const 三套写法：四种句柄各自怎么到达对象、const 声明怎么从右往左读、数组名什么时候退化成指针、指针 +1 到底跳多少字节。五处穿透 const 的违规由脚本逐个编译并必须失败，报错原文落盘。完成后可以读懂任意 const 声明并快速定位 read-only 类编译错误。

## Background

在带垃圾回收或全引用语义的语言里，"拿到一个对象"是透明操作：变量名就是入口，不需要关心内存地址，也没有指针和引用之分。

这套透明性在 C++ 里不存在，代价出现在两个时刻：

- 读别人的声明：`const int* const p` 这类类型写满屏幕，分不清哪一层是只读
- 运行期出错：空指针解引用、悬空引用（引用还绑着已销毁的对象）、越界访问都是同一个
  "段错误"，定位不了是哪个句柄（指针/引用这类到达对象的入口）出的问题

指针与引用如果只当作"差不多的东西"来用，这些错误无从排查。

C++ 的应对是把"能不能写、指向谁"编码进类型系统：const 是类型修饰符而非运行期开关，引用是类型层面的别名约定，指针是显式的地址容器。编译器在编译期就能拒绝所有越权写——本实验的五处违规会被逐个编译拒绝，报错原文就是证据。

## What

指针（pointer）是存地址的变量，`int* p = &x` 之后 `*p` 解引用到达 x；引用（reference）
是对象的别名，`int& r = x` 之后写 r 就是写 x。

const 是把只读性写进类型的修饰符，从右往左读：`const int*` 是"指向 const int 的指针"
（所指只读，术语叫低层 const），`int* const` 是"const 指针"（指针本身只读，术语叫顶层 const）。

![指针、引用与 const：句柄侧四个变量以不同约束到达同一对象，数组退化出第五个句柄](images/ptr_ref_const.svg)

上图怎么读：左侧句柄区是四个存地址或别名的变量，右侧存储区是被指物 x 与数组 a；四条汇聚到 x 的线各带不同的读写约束（对照节点上的 tag），cpc→x 是主路径（指针本身只读、所指可写）。dec 是第五个句柄——数组名 a 在表达式里退化出的 int*。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/core/02_ptr_ref_const/images/ptr_ref_const.html)
> （或本地打开 [`images/ptr_ref_const.html`](images/ptr_ref_const.html)）。

心智模型：把指针想象成遥控器（可以换电池重配对、可以是空的），把引用想象成电器的"另一个名字"。失效边界：C++ 编译器不允许"空引用"，也不允许引用改绑——这两点没有遥控器意义上的对应物，是语言强制的。

## When to Use

三件事发生时，这套区分直接决定你怎么写：

- 函数参数要不要"一定存在"：语义上必须传对象用 `int&`，允许"没有"用 `int*`（调用侧传 `nullptr`）
- 读到 `error: read-only variable is not assignable`，需要判断是顶层还是低层 const 限制了赋值
- 把数组传给函数后发现 `sizeof` 从 20 变成 8，需要知道退化发生在哪一步

初学阶段写练习程序时，不必刻意绕开引用去用指针：传参默认引用（`const T&` 只读、`T&` 可写），指针留给"可能为空"和"需要改指向"的场景。裸 `new`/裸指针所有权管理是项目 5（智能指针）的主题。

| 传参方式 | 调用侧写法 | 函数内要做什么 | 什么时候选它 |
|:---|:---|:---|:---|
| 值传递 `void f(int x)` | `f(a)` | 拿到副本，改动不影响原对象 | 小对象、需要隔离 |
| 指针传递 `void f(int* p)` | `f(&a)` | 必须判空，`*p` 解引用 | 允许"不传"、要改指向 |
| 引用传递 `void f(int& r)` | `f(a)` | 直接当别名用，无空值问题 | 参数必须存在、避免拷贝 |

## Quick Start

前置条件：macOS 自带 Apple clang，无需安装。所有命令在本目录执行，产物落在 `build/` 与 `logs/`。

**第一步：编译运行四个程序**，命令 `./ptr_ref_const.sh build`（static_assert 编译通过本身就是断言成立）：

```text
=====> [run] 依次执行，观察别名地址 / 退化类型 / 指针算术偏移
x=2 z=2 *cpcpi=2
x=3 sizeof(r)=4 sizeof(int*)=8
x=5  &x=0x16ddde958  &r=0x16ddde958  （两个地址相同 = 别名）
x=7 sizeof(x)=4 sizeof(r)=4 sizeof(p)=8
sizeof(a)=20  sizeof(int*)=8  （退化前后尺寸：20 → 8）
a=0x102f7c000  &a[0]=0x102f7c000  &a=0x102f7c000
三者数值相同、类型不同：a/首元素地址是 int*，&a 是 int(*)[5]
int*    +1 →  4 字节（sizeof(int)=4）
double* +1 →  8 字节（sizeof(double)=8）
Node*   +1 → 24 字节（sizeof(Node)=24：8+12+4 尾部填充）
断言通过：int*/double*/Node* 的 +1 偏移分别等于各自 sizeof
```

（节选；地址值每次运行不同，重点看关系：`&x == &r` 证明引用是别名；三个地址数值相同但 `&a` 的类型是 `int(*)[5]`；三种指针的 +1 偏移逐字节等于各自 `sizeof`。）

**第二步：五处穿透 const 的违规逐个编译**，命令 `./ptr_ref_const.sh break`，每一处必须编译失败：

```text
  ✅ VIOLATION_1 被编译器拒绝，报错已存 logs/const_violation_1.txt
  │ const_violations.cpp:16:10: error: read-only variable is not assignable
  ...
  ✅ VIOLATION_5 被编译器拒绝，报错已存 logs/const_violation_5.txt
  │ const_violations.cpp:30:19: error: constexpr variable 'n' must be initialized by a constant expression
  ...
=====> [base] 同一文件不带宏：全部违规被 #ifdef 挡住，正常编译运行
x=10 *cpi=10
  ✅ 违规点全部处于宏控制之下，基线干净
```

五处违规对应五类编译错误：低层 const 写、顶层 const 改指向、const 引用赋值、
`const int*` 初始化 `int*`、constexpr 拿运行期变量初始化。
报错原文完整保存在 `logs/const_violation_N.txt`，与源文件 VIOLATION_N 注释一一对应。

`./ptr_ref_const.sh all` 依次跑完两步；产物留给读者解剖，解剖完 `./ptr_ref_const.sh clean` 清理。

## How It Works

const 声明从右往左读，谁被 const 修饰谁只读：

| 声明 | 读法 | 只读的是 | 违规写法与编译错误 |
|:---|:---|:---|:---|
| `const int* cpi` | 指向 const int 的指针 | `*cpi`（所指之物） | `*cpi = 5` → read-only variable is not assignable |
| `int* const cpc` | const 指针 | `cpc`（指针本身） | `cpc = &y` → cannot assign to variable 'cpc' |
| `const int* const` | 双层都锁 | 两者 | 写哪个都报错 |

顶层/低层 const 的区别用 type traits（类型特征查询工具，例如 `std::is_const_v<T>` 在
编译期回答"T 这个类型本身是不是 const"）验证（const_readonly.cpp 内，断言即证据）：

```cpp
static_assert(!std::is_const_v<decltype(cpi)>, "const int* 的指针本身不是 const");
static_assert(std::is_const_v<decltype(cpc)>,  "int* const 的指针本身是 const（顶层）");
```

`constexpr` 则更进一步：初始化式必须是编译期常量，拿运行期变量初始化直接被拒（VIOLATION_5）。

数组名退化（decay）规则：数组在**表达式**里退化为指向首元素的指针，`int[5]` → `int*`；
例外：`sizeof(a)`、`&a`、`decltype(a)` 都不退化。decay.cpp 用七条 static_assert
固化这条规则，其中两条最关键：

```cpp
static_assert(std::is_same_v<decltype(a), int[5]>,   "decltype(a) 不退化");
static_assert(std::is_same_v<decltype(a + 0), int*>, "参与运算即退化");
```

退化解释了两个 Quick Start 现象：`sizeof(a)=20` 而 `sizeof(int*)=8`（尺寸塌缩）；
`a`、`&a[0]`、`&a` 地址数值相同但类型不同，`&a` 是 `int(*)[5]`，加 1 跳过整个数组。

函数形参 `int p[5]` 在签名里早已退化成 `int*`——数组传参后 `sizeof` 变 8 的根源。

指针算术的单位是 `sizeof(T)`：`int*` 跳 4 字节、`double*` 跳 8 字节、`Node*` 跳 24 字节。
arith.cpp 用 `char*` 差值实测偏移并断言等于 `sizeof(T)`。

顺带看到 Node 的尾部填充：`long` 8 + `char[12]` 12 = 20，按 8 对齐补到 24。

## Pitfalls & Q&A

- **现象：以为 `&r` 是"引用的地址"，比 `&x` 多一层**。实测 `&r == &x`（Quick Start 第三行）。原因：引用是别名，取它的地址就是取被别名对象的地址。解法：把引用当"x 的另一个名字"读代码，不想象成隐藏指针。
- **现象：数组传参后 `sizeof` 从 20 变 8**。原因：形参 `int p[5]` 早已退化成 `int*`，函数内拿到的是指针。解法：要保留尺寸用 `std::array<int,5>` 或数组引用 `int(&a)[5]`；只遍历则同时传长度。
- **现象：返回局部变量的引用，编译可能只给警告，运行才崩**。原因：引用的生存期由程序员保证，编译器拦不住所有情况。解法：引用只绑定确定存活的对象；悬空场景的系统性排查见清单项目 21（string_view 悬挂）。

**Q1：指针和引用底层是不是同一个东西？** 通常都是地址，ABI（Application Binary
Interface，二进制层面的调用与传参约定）层引用按指针方式传递。但语义层必须分开：引用
不允许空、不改绑、`sizeof` 跟随对象，这些性质写进了类型系统——把它们当"语法糖"会在
判空与改绑上写出错误代码。

**Q2：什么时候用指针，什么时候用引用？** 参数必须存在用引用（`T&`/`const T&`），允许"没有"用指针（传 `nullptr`）；需要改指向（链表遍历、游标）、与 C 库交互、容器内直接存句柄时用指针。引用优先，指针补位。

**Q3：顶层 const 参与函数重载吗？** 按值传参时不参与——`void f(int)` 与 `void f(const int)`
是同一签名，后者只是函数内只读。

低层 const 参与——`void f(int*)` 与 `void f(const int*)` 是两个不同重载，const 实参匹配后者。
这与"顶层 const 不改变拷贝行为、低层 const 改变类型"一脉相承。
