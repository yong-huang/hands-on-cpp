# 13 · vector 越界：operator[] 零检查与断言防线

> 同一份 `v[i]` 越界代码，编译开关一换就是两种命运：release（-O2 默认）里 operator[] 零检查，越界读一路踩进未映射区真实 SIGSEGV（段错误：进程访问了无权访问的内存后被内核终止的信号）；加 `-D_GLIBCXX_ASSERTIONS` 后断言当场拦下（`Assertion '__n < this->size()' failed`，SIGABRT——进程异常终止的信号）。两个 core（崩溃时内核把寄存器与内存现场转储成的磁盘文件）并排解剖：release 的 bt（backtrace，gdb 回溯调用链的命令，#0 是最内层崩点帧）#0 直接是 main 的案发行，assert 版的 abort 链经 `__glibcxx_assert_fail → operator[] (__n=0)` 回溯到同一行——同一案发行，两种防线。release 的 operator[] 已被内联（编译器把被调函数的函数体直接编进调用处，不再产生独立栈帧），所以 bt 里没有它的独立帧。

## Background

STL 的越界崩溃有个迷惑现象：同一份代码，debug 构建能跑（或崩得很清楚），release 构建崩得莫名（或干脆不崩、带着脏数据继续跑）。

没有分档意识时，排查会陷入"我本地怎么是好的"的争论；上线后的偶发崩溃也难以与开发期日志对上号。

答案在 libstdc++ 的三档检查策略：`operator[]` 为性能默认零检查，`_GLIBCXX_ASSERTIONS` 宏提供轻量断言，`.at()` 永远检查。读懂三档，"debug 能跑 release 崩"从玄学变成配置问题。

## What

`std::vector` 的三种元素访问方式与检查强度：

| 访问方式 | 检查 | 越界后果 | 适合 |
|:---|:---|:---|:---|
| `operator[]`（release 默认） | 无 | 未定义行为：读垃圾或 SIGSEGV | 确信不越界的热路径（频繁执行、对性能敏感的代码段） |
| `operator[]` + `_GLIBCXX_ASSERTIONS` | 轻量断言 | 当场 abort，消息含表达式 | 测试/CI 构建 |
| `.at()` | 永远检查 | 抛 `std::out_of_range`（可捕获） | 边界不可信的输入路径 |

可以把三档想成同一扇门的三种门禁：第一档没锁（快，但谁都进得去），第二档装了报警器（进来就响，程序终止），第三档是指纹锁（不合规则抛异常给上层处理）。

但和门禁不同的是，第二档的报警器要编译时才装上——部署的二进制里有没有它，取决于构建命令行。

两个 core 的证据流：

![同一份 vector 越界代码：release 裸奔 SIGSEGV vs 断言拦截 SIGABRT，两条链落在同一行](images/vector_oob.svg)

上图怎么读：上两条泳道是同一源码的两种构建——release 的 bt #0 直接是 main :11（operator[] 内联进调用方，崩点即案发行）。

assert 版多一条 abort 链（__glibcxx_assert_fail → operator[] __n=0 → main :11）。两条链汇入"三档检查"对照表。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/13_vector_oob/images/vector_oob.html)
> （或本地打开 [`images/vector_oob.html`](images/vector_oob.html)）。

## When to Use

三件事发生时，本实验的对照法直接用：

- "本地 debug 能跑、线上 release 崩"的经典悬案——先查构建开关差异
- 崩溃 bt 深入 libstdc++ 内部帧——辨认 `__glibcxx_assert_fail` 与 operator[] 链
- 为 CI 选构建开关——本案 assert 版的拦截正是 `_GLIBCXX_ASSERTIONS` 的价值演示

什么时候不需要：已经用 `.at()` 且异常路径有测试的代码；越界距离极小且落在同页内（读垃圾不崩）——那是更危险的静默污染，要靠 ASan（AddressSanitizer，编译时加 `-fsanitize=address` 的内存错误检测器）。

| 构建 | 越界行为 | 本实验对应 |
|:---|:---|:---|
| release 默认 | 未定义行为 | SIGSEGV，bt #0 = main :11 |
| + `_GLIBCXX_ASSERTIONS` | abort + 断言消息 | SIGABRT，消息含 `'__n < size'` |
| 代码改用 `.at()` | 抛异常（可捕获） | 不造 core，另行实验 |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器。

**第一步：两个构建各自真实崩溃**（`./run.sh crash`）：

```text
=====> [crash] release 版真实 SIGSEGV（139）；assert 版当场终止（134）
  ✅ release：exit 139，core 落盘（operator[] 裸奔到底）
  ✅ assert：exit 134，当场拦截
  ---- assert 版的断言消息（stderr 原文，消息中段的函数签名很长，模板参数以 ... 略） ----
  │ /usr/include/c++/13/bits/stl_vector.h:1128: ...: Assertion '__n < this->size()' failed.
  │ （完整单行消息含实例化后的 operator[] 函数签名，见 cores/assert/assert.log）
```

**第二步：两个 core 并排断案**（`./run.sh analyze`）：

```text
=====> [analyzeR] release core：bt #0 深入 vector 内部帧（operator[] 内联后的形态）
  │ ...（gdb 载入 core 的前导 4 行，完整见 logs/analyzeR.txt；同一 #0 由启动信息、bt、`frame 0` 各打一次，重复行保留）...
  │ Program terminated with signal SIGSEGV, Segmentation fault.
  │ #0  main (argc=<optimized out>, argv=<optimized out>) at vector_oob.cpp:11
  │ 11	        sum += v[i];                            /* ← 案发行：operator[] 无边界检查 */
  │ #0  main (argc=<optimized out>, argv=<optimized out>) at vector_oob.cpp:11
  │ 11	        sum += v[i];                            /* ← 案发行：operator[] 无边界检查 */
  │ #0  main (argc=<optimized out>, argv=<optimized out>) at vector_oob.cpp:11
  │ #0  main (argc=<optimized out>, argv=<optimized out>) at vector_oob.cpp:11
  │ 11	        sum += v[i];                            /* ← 案发行：operator[] 无边界检查 */
  │ pc             0xaaaad15c09b8      0xaaaad15c09b8 <main(int, char**)+120>
  ✅ release：崩溃定位完成（行号仍指 vector_oob.cpp:11 的 v[i]）

=====> [analyzeA] assert 版对照：abort 链 + 断言消息与案发行互证
  │ ...（#0 pthread_kill / #1 pthread_kill_internal / #2 raise / #3 abort 投递帧略，完整 8 帧见 logs/analyzeA.txt）...
  │ #4  0x0000ffffbbc0276c in std::__glibcxx_assert_fail(char const*, int, char const*, char const*) () from /lib/aarch64-linux-gnu/libstdc++.so.6
  │ #5  0x0000aaaad77709d4 in std::vector<int, std::allocator<int> >::operator[] (this=<optimized out>, __n=0) at /usr/include/c++/13/bits/stl_vector.h:1126
  │ #7  main (argc=<optimized out>, argv=<optimized out>) at vector_oob.cpp:11
  ✅ assert：abort 链经 __glibcxx_assert_fail → operator[]（__n=0）回溯 —— 与 release 崩溃行同源
```

诚实预期：两版的函数名与行号（vector_oob.cpp:11、stl_vector.h:1126）稳定；地址、threadid、`argc/argv=<optimized out>`（-O2 把参数收进寄存器）每次运行不同。

analyzeA 的屏幕输出止于 #5；#6/#7（含 main :11）在 logs/analyzeA.txt 里对照。

bash 会打印两行 Segmentation fault/Aborted 播报；g++ 每次编译打两条 unused parameter 警告（`./run.sh all` 重建两轮，共见 8 条）。

载入 assert core 时 gdb 会先打一行找不到 pthread_kill.c 源码的 warning——均属正常。

release 版 bt #0 直接是 main——-O2 把 operator[] 内联进调用方，崩点即案发行。assert 版断言消息里的 `stl_vector.h:1128` 是 libstdc++ 头文件行，与业务行 :11 经 bt 链关联。

## How It Works

### 手动断案：两条链的逐帧通读

对 release 的 core 手动走一遍（transcript 逐字来自真实会话；地址每次运行不同）。容器里执行 `gdb -q build/vo_release cores/release/core`：

```text
Reading symbols from build/vo_release...
...（[New LWP 21] 与 libthread_db 初始化三行，略）...
Core was generated by `../../build/vo_release'.
Program terminated with signal SIGSEGV, Segmentation fault.
#0  main (argc=<optimized out>, argv=<optimized out>) at vector_oob.cpp:11
11	        sum += v[i];                            /* ← 案发行：operator[] 无边界检查 */
(gdb) bt 4
#0  main (argc=<optimized out>, argv=<optimized out>) at vector_oob.cpp:11
(gdb) info locals
i = <optimized out>
v = std::vector of length 3, capacity 3 = {10, 20, 30}
sum = <optimized out>
(gdb)
```

这个 core 的 bt 回溯到 #0 就到头了——不是栈坏了，是 gdb 默认不显示 main 以上的帧（`show backtrace past-main` 可见默认 off）。

`set backtrace past-main on` 就能翻出 libc 启动例程 `__libc_start_call_main → __libc_start_main → _start`。

本篇定案只需要 #0：内联让崩点与案发行完全重合。

两个值得停下来看的细节：其一，#0 就是 main 本身——-O2 把 operator[] 内联进了循环。

越界访问的崩点与业务代码行号重合，bt 里没有"中间帧"。

其二，`info locals` 仍能看到 v 的内容（length 3, capacity 3）与初值 {10, 20, 30}——但 i 与 sum 已是 `<optimized out>`，-O2 把循环变量收进了寄存器（项目 3 讲过 -O0/-O2 的取证差异，这里是 release 版天然的状态）。

### assert 版的 abort 链：断言如何指认到下标

assert 版的 bt 是另一副骨架：#0/#1 是投递链（pthread_kill / pthread_kill_internal），#2 raise，#3 abort。

#4 `std::__glibcxx_assert_fail` 是 libstdc++ 的断言失败处理器；#5/#6 都是 operator[] 的帧（同一访问点在 bt 里出现两行，是 -O2 下部分内联的常态）；#7 main :11 是业务行。

`__n=0` 是 -O2 下的寄存器残留值（循环中第一个越界下标是 3，读 bt 时以消息里的 `'__n < this->size()'` 为准）。

#7 main :11 与 release 的崩点同源——同一行代码，断言版在它执行前拦下。

stderr 消息与 bt 互证：消息给出断言表达式 `'__n < this->size()'` 与头文件位置（stl_vector.h:1128）。

bt 给出调用链与业务行。

assert 版把"越界"从未定义行为变成确定性报告，代价是每次 operator[] 多一次比较

——CI 冒烟构建值得付这个价。

### 三档怎么选

`operator[]` 零检查是性能取舍，不是疏漏——本篇 assert 版 bt 的 #5/#6（stl_vector.h:1126）就是 operator[] 的实现帧，release 版连这个帧都不出现（被内联）。

"穿过 STL 内部帧"的通法见 gdb 断案清单项目 14（迭代器失效）。

工程惯例：热路径用 `[]` 并靠评审与测试保边界，测试/CI 构建加 `_GLIBCXX_ASSERTIONS` 让越界当场炸，输入不可信的路径用 `.at()` 接 `std::out_of_range`。三档在同一个二进制里可以共存（`.at()` 不受宏影响，始终检查）。

## Pitfalls & Q&A

- **现象：release 版越界读没崩，程序带着垃圾值继续跑**。越界距离小（落在同一页内）时读操作不触发缺页（page fault，访问的虚拟地址没有对应物理映射时内核发出的异常）。解法：把"没崩"当"没错"是 UAF（use-after-free，释放后使用）式的自我麻痹——上 ASan 或加 `_GLIBCXX_ASSERTIONS`。
- **现象：`-D_GLIBCXX_ASSERTIONS` 让性能测试掉了 10%+**。每条 `[]` 多一次比较与分支，热循环确实有感。解法：CI/测试构建加宏，性能基线构建不加；两者都必须跑同一套正确性测试。
- **现象：assert 版消息里的行号是 stl_vector.h 不是自己的代码**。断言在 libstdc++ 头文件里触发（operator[] 的实现处）。解法：bt 往下翻到业务帧（#7 main :11）——头文件行定位"哪个检查拦的"，业务行定位"谁越界的"。

**Q1：`_GLIBCXX_ASSERTIONS` 与 `-D_GLIBCXX_DEBUG` 有什么区别？** ASSERTIONS 是轻量断言（只加检查，容器布局不变，可与 release 同布局混链接）。

`_GLIBCXX_DEBUG` 是全调试模式（容器换成带检查的包装类型，布局改变、ABI 不兼容，性能掉得更多）。CI 推荐 ASSERTIONS。

**Q2：为什么 release 版 bt 里没有 operator[] 帧？** -O2 内联：operator[] 的实现（两行指针算术）直接编进了循环体。这同时解释了崩点即案发行——不内联时 #0 会是

 `std::vector<int>::operator[]`（断言版的 #5 就是未被内联的它，因为断言调用阻碍了内联）。

**Q3：`.at()` 抛的异常没人接会怎样？** `std::terminate` → abort → SIGABRT core（项目 15 的主题：未捕获异常）。它与断言版的差别在于：异常可以被上层捕获并优雅处理，断言没有回头路。

**Q4：越界写（`v[i] = x`）与本案的越界读表现会不同吗？** 更危险：读越界拿垃圾值（可能不崩），写越界会破坏堆上相邻数据（vector 的元素连续存放，写越界直接踩堆区）。

后果形态接近项目 11 的堆溢出，ASan 与断言宏同样是最短路径。
