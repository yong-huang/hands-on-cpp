# 03 · 内存分区与动态内存：new/delete vs malloc/free

> 一条程序打印栈/堆/全局/常量/代码五区的真实地址并逐行归区；用三个现场演示 new 与 malloc 的三大区别；两处泄漏事故现场分别被"构造/析构计数断言（数一数构造与析构各发生几次，不相等即泄漏）"和 ASan（下文 Background 有解释）抓获；最后在预分配 buffer 上演示一次 placement new（在已分好的内存上直接构造对象）。完成后可以读懂崩溃地址属于哪个区、说清 new 和 malloc 的每一条区别、知道 macOS 上怎么抓泄漏。

## Background

在垃圾回收语言里，内存是自动的：对象没人用了就有回收器来收，程序员从不接触"地址"这个概念。

这套自动性在 C++ 里换成了显式选择，代价出现在三个时刻：

- 忘了释放：内存被静默吃掉（泄漏不崩溃，长驻服务慢慢吃满）
- 释放方式不对：内存分配器（allocator，运行库里替 new/malloc 管理堆内存申请与回收的
  组件）的记账信息被写坏，程序崩在离案发现场很远的别处
- 看崩溃报告里的一串地址，分不清它属于栈还是堆

三类问题的共同根源是"存储期"（storage duration，一段内存的生命周期由谁决定）没有被显式管理。

C++ 的应对分两层。语言层把存储期做成显式选择：栈上自动、堆上手动（`new`/`delete` 配对）、
全局静态。

工具层把错误当场化：ASan（AddressSanitizer，clang 内置的内存错误检测器，靠在内存块两侧
布置"红区"守卫并替换分配器实现）在越界与错配发生的当场报警，而不是延迟到别处崩溃。

## What

C++ 程序的内存分五个区：代码区（机器码）、常量区（字符串字面量等只读数据）、全局静态区
（全局变量与 static 变量）、堆区（`new`/`malloc` 申请）、栈区（函数内局部变量）。五区对应
三种存储期：栈自动（函数返回即回收）、堆动态（谁申请谁释放）、全局静态（整个运行期）。

![进程内存五区：加载器、函数调用、new/malloc 三个入口各自把数据放进哪个区](images/memory_zones.svg)

上图怎么读：左侧三个入口（加载器 dyld、函数调用、new/malloc）各自把数据送进右侧存储区，
五区按 macOS 实测地址从上往下排列——栈地址最高、代码区最低。图底部两个结论卡（高亮框）
是本机实测出的两个"和教科书不一样"的事实。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/core/03_memory_zones/images/memory_zones.html)
> （或本地打开 [`images/memory_zones.html`](images/memory_zones.html)）。

心智模型：把五个区想象成酒店的不同房型——栈是钟点房（前台自动安排、退房全自动），堆是
长租房（自己签约自己退，忘了退就一直占着），全局区是产权房（程序一启动就在，住到程序结束）。

失效边界：`new` 与 `malloc` 都在堆区租房，但 `new` 是"拎包入住"（构造函数已跑过），
`malloc` 只给空房间；另外 macOS 上常量区与代码区同在 __TEXT 段（Mach-O——macOS 的
可执行文件格式——里的代码段），"五区"是教学模型，物理段只有三块。

## When to Use

这套分区模型在三件事上有直接产出：

- 看崩溃报告里的地址能归区：`0x16…` 开头在栈、`0x100…` 段内是全局/代码、堆地址由分配器给出——归区决定了下一步查什么
- 排查内存泄漏：知道"有构造无析构就是泄漏"，用计数断言或工具把静默问题变成显式报告
- 决定一个变量放哪：局部变量默认栈、跨函数共享且生命周期不确定的上堆（智能指针——用
  对象生命周期自动管理堆内存的库组件，本系列 [docs/cpp.md](../../docs/cpp.md) 项目 5
  会手写一个）、配置类只读数据全局

一次性运行的小工具不必纠结泄漏（进程退出时操作系统回收全部内存）；长驻服务里泄漏才是致命问题。排查手段对比如下：

| 手段 | 能抓什么 | macOS 实测结论 |
|:---|:---|:---|
| ASan | 越界、配对错误、UAF（use-after-free，访问已释放的内存） | ✅ 实测可用（红区 + 分配器校验） |
| ASan 泄漏检测（LSan） | new 不 delete | ❌ 实测不支持，显式开启会让 ASan 失效 |
| 构造/析构计数断言 | 泄漏（定义级） | ✅ 实测可用，跨平台 |
| valgrind（Linux 常用的内存分析工具） | 泄漏 + 越界 | ❌ macOS 新版不可用 |

## Quick Start

前置条件：macOS 自带 Apple clang，无需安装。所有命令在本目录执行，产物落在 `build/` 与 `logs/`。

### 第一步：五区实测

命令 `./memory_zones.sh zones`：

```text
[代码区    ] main                 0x100464580
[常量区    ] 字面量 "hello, zones"   0x100464798
[全局区·已初始化] g_init            0x10046c000
[全局区·静态      ] g_static           0x10046c004
[全局区·零初始化] g_zero            0x10046c008
[堆区      ] new int               0x100b89420
[堆区      ] malloc(64)            0x100b89430
[栈区      ] stack_var             0x16f99a928
断言通过：全局区(0x10046c000) > 代码区(0x100464580)，__TEXT 在前 __DATA 在后
```

（地址值每次运行不同，重点看相对关系：栈 `0x16…` 最高、堆居中、全局与代码在 `0x100…` 段内且 __TEXT 在 __DATA 之前——__TEXT/__DATA 分别是该可执行文件格式里的代码段与全局数据段。）

### 第二步：new vs malloc 三大区别

命令 `./memory_zones.sh contract`：

```text
-- 区别一：类型安全 --
  Widget(1) 构造
  malloc 得到的内存未经构造：id=0（值不可依赖，本次恰好为 0）
  new 得到的对象已构造：  id=1 tag=w1
  ...
-- 区别三：失败行为 --
  malloc 失败 → 返回空指针：NULL
  new 失败 → 抛 std::bad_alloc：std::bad_alloc
  new(std::nothrow) 失败返回：NULL
```

（节选）malloc 的裸内存没有构造、new 走完整构造析构链；请求超出分配器上限时，malloc
返回空指针、new 抛 `std::bad_alloc` 异常、`new(std::nothrow)` 返回空指针——三种失败
模式都可以编程处理。

### 第三步：两处泄漏事故现场

命令 `./memory_zones.sh leaks`：

```text
  │ 构造 4 次，析构 3 次
  ✅ 构造 4 > 析构 3 —— 有构造无析构就是泄漏的定义；报告存 logs/leak_new_behavior.txt
  ⚠️ Linux 的 ASan 会用 LeakSanitizer 当场报此泄漏；macOS 无 LSan（实测），所以用计数断言
  ...
  │ ==56371==ERROR: AddressSanitizer: attempting free on address which was not malloc()-ed: 0x603000000f80 in thread T0
=====> [leak-3] 修复版（不带宏）：正确配对，ASan 零报告退出
  ✅ 构造 3 = 析构 3，ASan 零报告退出
```

（运行这一步时终端会打印一行 "Abort trap: 6"——这是出错程序被 ASan 终止的预期现象，
脚本本身正常退出；报错行里的进程号与地址每次运行不同。）new 不 delete 的泄漏在 macOS
上没有现成工具能抓（无 LSan），计数断言抓的是泄漏的定义本身。

new[] 误写 delete 则被 ASan 以"释放了不是 malloc 来的地址"报出；编译期还有
`-Wmismatched-new-delete` 警告双保险。

### 第四、五步与清理

第四步 `./memory_zones.sh asan` 演示 ASan 抓堆越界：预期失败退出，报告存
`logs/asan_overflow.txt`（终端同样有一行 "Abort trap: 6"，属预期）。

第五步 `./memory_zones.sh placement` 演示 placement new 全链路：正常退出，依次打印
构造、手动析构、buffer 复用三段。

`all` 依次跑完五步；查看完 `logs/` 里的报告后，运行 `./memory_zones.sh clean` 清理。

## How It Works

五区对照表（macOS arm64 实测）：

| 区 | 存什么 | 存储期 | 速度 | 实测地址特征 |
|:---|:---|:---|:---|:---|
| 栈 | 局部变量、参数、返回地址 | 自动（函数作用域） | 最快（移动栈指针） | `0x16…` 全场最高 |
| 堆 | new/malloc 的对象 | 动态（手动/RAII） | 慢（通用分配器查找） | 分配器给出，居中 |
| 全局静态 | 全局变量、static 变量 | 静态（整个运行期） | 启动时确定 | `0x100…` __DATA 段 |
| 常量 | 字符串字面量、只读数据 | 静态，只读 | 同代码区 | __TEXT 段内 |
| 代码 | 函数机器码 | 静态，只读 | — | `0x100…` __TEXT 段最低 |

表中 RAII（Resource Acquisition Is Initialization，资源获取即初始化）指把释放动作写进
析构函数、对象出作用域自动释放的写法，本系列项目 5 会专门练。

new 与 malloc 的三大区别，逐条对应 contract 步骤的输出：

| 区别 | malloc / free | new / delete |
|:---|:---|:---|
| 类型 | 返回 `void*`，需要强转 | 直接返回 `T*`，无强转 |
| 对象生命周期 | 只给内存，不调构造/析构 | 调构造函数，`delete` 调析构函数 |
| 失败行为 | 返回 `NULL` | 抛 `std::bad_alloc`；`new(std::nothrow)` 返回空 |

placement new 的四条纪律（placement.cpp 全部演示）：buffer 用 `alignas(T)` 保证对齐；
构造用 `new (buf) T(...)` 只调构造不分配；释放只能手动调用 `a->~T()`，绝不能 `delete`
（buffer 不是 new 来的）。

同一块 buffer 在析构后可以原地复用再构造。这套机制是标准库容器的地基——vector 扩容搬移
元素时正是在自己的大块内存上原地构造（见 [docs/cpp.md](../../docs/cpp.md) 清单项目 19）。

ASan 的红区原理一句话：分配器在每个内存块两侧布置毒化守卫内存（红区），越界写一踩中就
触发报告。

`delete[]` 误写 `delete` 则在分配器校验时以"释放了不是 malloc 来的地址"报出。两类检查
的共同价值：把错误从"延迟爆炸"变成"当场报警"。

## Pitfalls & Q&A

- **现象：macOS 上设 `ASAN_OPTIONS=detect_leaks=1`，ASan 反而整体失效**。实测输出
  "detect_leaks is not supported on this platform"。解法：macOS 不设该选项；泄漏用
  计数断言（leak-1），Linux 同代码可直接用 LSan。
- **现象：泄漏程序不崩溃、没有任何报错**。原因：泄漏是静默的——分配照常成功，只是没人
  释放；一次性程序退出时操作系统回收全部内存，泄漏只对长驻服务致命。解法：计数断言把
  "构造了没析构"变成可检出的显式信号。
- **现象：`delete arr` 写错（应为 `delete[] arr`）只析构了一个元素**。原因：单对象
  `delete` 只调一次析构就把整块内存交给分配器。解法：编译期 `-Wmismatched-new-delete`
  警告 + ASan 分配器校验双保险；new[] 与 delete[] 严格配对。

**Q1：栈为什么比堆快？** 栈分配只是把栈指针（SP 寄存器）向低地址移几个字节，函数返回时移回去即可，编译器在编译期就算好了每帧的偏移；堆要走通用分配器：找合适的空闲块、维护账本、处理线程竞争。这也是"局部变量优先"的工程依据。

**Q2：`new` 到底有几种形态？** 三种：普通 `new T`（分配+构造，失败抛异常）、`new(std::nothrow) T`（失败返回空指针）、`new (ptr) T`（placement new，只在 ptr 上构造不分配，析构手动配对）。本实验三种都出现了，第三种是标准库容器的地基。

**Q3：`__BSS` 是什么，为什么零初始化全局变量不占可执行文件体积？** BSS（Block Started
by Symbol，可执行文件里只记录"这里需要 N 字节零填充"的段）不存储内容本身——零初始化
变量在文件里只占几字节元数据，加载时由系统补零。`g_init` 的 42 则真正存进 __DATA 段。
