# 04 · 拷贝控制三法则：手写 MyString

> 先制造两起浅拷贝事故（double-free 与 heap-use-after-free，ASan——下文 Background 有解释——各抓一例），看编译器拒绝"传值的拷贝构造"，再手写一个完整三法则的 MyString：深拷贝互不影响、自赋值安全、链式赋值、传值返回无泄漏，7 项断言 + ASan 零报告收尾。完成后可以徒手写出安全的资源管理类，并讲清每条规则背后的"为什么"。

## Background

大多数语言里复制一个字符串不需要想任何事：复制的是内容，两份各自独立。

C++ 的默认行为不同：编译器生成的拷贝是"成员逐个复制"——类里有 `char*` 裸指针成员时，
复制的只是指针值本身（浅拷贝，shallow copy，只复制地址不复制指向的内容）。

两个对象从此共享同一块堆内存，析构时各释放一次（即 double-free，双重释放）；或者一方
释放后另一方还在读（即 use-after-free，释放后使用）。语法完全合法，崩法千奇百怪。

C++ 的应对是三法则（Rule of Three）：类需要自定义析构函数、拷贝构造函数、拷贝赋值运算符
三者之一时，通常三个都需要——析构声明"这块资源要手动释放"，拷贝构造与拷贝赋值则负责
"复制资源本身而不是指针"。

本实验先看两种事故的 ASan（AddressSanitizer，clang 内置的内存错误检测器，靠在内存块
两侧布置红区守卫并在释放时校验分配记录）报告，再手写一套完整的三法则实现。

## What

三法则针对的是"管理资源的类"（成员持有 `char*`、文件句柄、socket 等堆资源）。浅拷贝的反面是深拷贝（deep copy，为副本分配新内存并复制内容），三件套的分工：拷贝构造负责"新对象从旧对象诞生"，拷贝赋值负责"已存在对象接管新值"，析构负责"终结时释放"。

![浅拷贝与深拷贝：默认拷贝让两个对象指向同一块堆内存，三法则让各有一份](images/my_string.svg)

上图怎么读：左侧是四个对象（各持一个 `char*` 句柄），右侧是堆内存块（`delete` 的目标）；
上两条红线是默认拷贝——"指针原样复制"让 a、b 落在同一块内存，这就是双重释放（double-free）
的起点。

下两条绿线是手写三法则后的效果——各自的 `new` + 内容复制，改 `s2` 不影响 `s1`。底部
两张结论卡（高亮框）是三法则口诀与浅拷贝的两个崩溃点（双重释放与释放后使用）。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/core/04_my_string/images/my_string.html)
> （或本地打开 [`images/my_string.html`](images/my_string.html)）。

心智模型：把堆内存想成房间，指针想成钥匙——浅拷贝是"配了两把同一扇门的钥匙"：一方退房
（析构）后，另一方手里的钥匙打不开门了（use-after-free）；双方都退房就是同一间房被退
两次（double-free）。

类比失效之处：真实的钥匙只是开门凭据，C++ 的指针还隐含"谁负责退房"的所有权约定——三法则
就是把退房责任写清楚的人为规则。

另有一条适用边界：不是所有类都要写三件套——成员全是 `std::string`/`std::vector` 这类
值语义（复制即得到独立副本，如同 int）类型时，默认拷贝已经是深拷贝，什么都不用写
（Rule of Zero，零法则，见 [docs/cpp.md](../../docs/cpp.md) 清单项目 5）。

## When to Use

判断与动手的时机：

- 类成员里有裸资源句柄（`char*`、`FILE*`、socket）：必须写三件套，否则默认浅拷贝就是事故
- 读别人的类：看到析构函数里有 `delete`，立刻检查拷贝构造与拷贝赋值是否成套
- 反面：成员全是标准容器与值类型时，默认拷贝即深拷贝，手写反而画蛇添足

| 策略 | 写法 | 适用场景 |
|:---|:---|:---|
| 深拷贝（本实验） | 手写三件套 | 每个对象独占一份资源 |
| 禁止拷贝 | `MyString(const MyString&) = delete` | 资源不可复制（如锁、文件句柄） |
| 共享计数 | 拷贝时引用计数（记录当前共有几方在使用，每多一份拷贝 +1，归零才真正释放） | 多方共用一份资源（见 [docs/cpp.md](../../docs/cpp.md) 项目 5 手写 SharedPtr） |
| 零法则 | 什么都不写，成员用标准容器 | 成员全部可自动正确拷贝 |

## Quick Start

前置条件：macOS 自带 Apple clang，无需安装。所有命令在本目录执行，产物落在 `build/` 与 `logs/`。

### 第一步：浅拷贝事故现场

命令 `./my_string.sh break`：

```text
  │ ==59770==ERROR: AddressSanitizer: attempting double-free on 0x602000000970 in thread T0:
  ...
  │ ==59780==ERROR: AddressSanitizer: heap-use-after-free on address 0x602000000990 at pc 0x0001056b6ed0 bp 0x00016b11a7e0 sp 0x00016b119f70
  ...
  │ bad_string.cpp:26:37: error: copy constructor must pass its first argument by reference
```

（进程号、地址、pc（程序计数器，崩溃时的指令地址）值每次运行不同；终端各有一行
"Abort trap: 6"，是出错程序被 ASan 终止的预期现象。）三段分别对应：浅拷贝后双重释放、
活着的拷贝读悬空内存、编译器拒绝"传值的拷贝构造"（传参要拷贝，拷贝又调拷贝构造，
无限递归）。完整报告在 `logs/` 下。

### 第二步：手写 MyString 自测

命令 `./my_string.sh test`：

```text
1. 深拷贝互不影响：s1=hello s2=Xello
2. 自赋值与链式赋值安全
3. 传值/返回：副本可改、原件不变、无泄漏
4. 容器内拷贝仍为深拷贝
ALL TESTS PASSED (7 项断言)
```

七个断言覆盖六件事（深拷贝一项含两条检查）：副本内容与原件一致、改副本原件不动、自赋值
后内容完好、`a = b = c` 链式赋值、传值函数改副本不影响原件、按值返回无泄漏、`vector`
内拷贝仍为深拷贝。ASan 全程在场，零报告退出。

`./my_string.sh all` 依次跑完两步；查看完 `logs/` 里的报告后，运行 `./my_string.sh clean` 清理。

## How It Works

三件套各自的职责与关键写法：

1. **析构函数**：`delete[] data_`——三法则存在的理由就在这行：析构说明"资源要手动释放"，于是复制也必须复制资源本身。
2. **拷贝构造**：参数必须是 `const MyString&`（const 引用，只读别名）。传值版本编译器
直接拒绝（第一步第三段报错）；`const` 则让临时对象（表达式中间产生的无名对象）和只读
对象都能作为拷贝源。
3. **拷贝赋值**：四步纪律缺一不可——

```cpp
MyString& operator=(const MyString& other) {
    if (this != &other) {                          // ① 自赋值检查
        char* fresh = new char[other.size_ + 1];   // ② 先分配新的
        std::memcpy(fresh, other.data_, other.size_ + 1);
        delete[] data_;                            // ③ 再释放旧的
        data_ = fresh;                             //    （②先于③：new 失败时原对象仍完好）
        size_ = other.size_;
    }
    return *this;                                  // ④ 返回引用，支持链式
}
```

②与③的顺序是异常安全（exception safety，操作中途抛异常也不留下损坏状态，详见 Q3）的
要点：先 `delete` 再 `new`，一旦 `new` 抛异常（本系列 [docs/cpp.md](../../docs/cpp.md)
项目 3 实测过），对象只剩一个已释放的悬空指针。

先 `new` 成功再 `delete`，任何时刻对象都完好。

成员声明顺序还有一处暗坑：成员按**声明顺序**初始化（与初始化列表——构造函数冒号后、
函数体前的 `: size_(…)` 部分——的书写顺序无关），`size_` 必须声明在 `data_` 之前，
否则 `new char[size_ + 1]` 用的是未初始化的 `size_`。

本实验实现时就触发过 `-Wreorder-ctor`（初始化顺序与声明顺序不一致）与 `-Wuninitialized`
（用未初始化的 `size_` 计算尺寸）这两个警告，把 `size_` 声明在 `data_` 之前即消除。

## Pitfalls & Q&A

- **现象：`s = s` 之后对象内容损坏**。原因：没有自赋值检查的 `operator=` 会先
  `delete[] data_`，随后从"已释放的自己"复制内容。解法：①步的 `this != &other` 检查；
  clang 的 `-Wself-assign-overloaded` 只抓字面自赋值，经引用绕写后不可依赖，检查必须手写。
- **现象：浅拷贝程序不崩，直到某个对象析构才爆**。原因：共享内存在双方都活着时相安无事，第一声爆炸来自先析构的那一方。解法：写资源类时先跑一遍 ASan 用例（本实验 break 步骤的两个现场可以直接抄）。
- **现象：`BadByValue(const BadByValue other)` 编译失败**。原因：拷贝构造传值会无限递归，语言直接禁止（报错原文见 `logs/ctor_by_value_error.txt`）。解法：参数写 `const MyString&`；这也回答了"为什么必须是引用"。

**Q1：三法则、五法则、零法则什么关系？** 三法则面向裸资源；C++11 加入移动语义后扩为
五法则（多了移动构造与移动赋值，见 [docs/cpp.md](../../docs/cpp.md) 项目 6）。

零法则更优先：成员全用 `std::string`/`std::vector`/智能指针（用对象生命周期自动管理
堆内存的库组件，见 [docs/cpp.md](../../docs/cpp.md) 项目 5）这类"自己管自己"的类型，
默认拷贝天然正确，三件套都不用写。

**Q2：`operator=` 为什么返回引用而不是 `void`？** 为了支持 `a = b = c` 的链式写法：`b = c` 的返回值成为 `a =` 的实参。返回 `void` 语法也合法，但会破坏与内置类型一致的惯用法。

**Q3：先 new 后 delete 的顺序值得这么讲究吗？** 值得，这是"异常安全"（exception safety，操作中途抛异常也不留下损坏状态）的最小案例。更彻底的写法是 copy-and-swap：先构造副本，再与 `*this` 交换——自赋值检查都可以省去，代价是一次额外拷贝，工程上常见。
