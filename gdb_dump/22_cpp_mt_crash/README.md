# 22 · C++ 线程崩溃：std::thread 的终止链与 joinable 陷阱

> 多线程 C++ 程序有两类"运行时主动处决"：worker 线程抛异常无人接住——异常不能跨线程传播，线程边界直达 std::terminate（case A）；std::thread 对象析构时仍 joinable——~thread() 里再调一次 std::terminate（case B）。两个 case 各自真实崩出 SIGABRT core：case A 的 bt 是项目 15 式完整终止链（terminate 与 __cxa_throw 相邻、throw 行在场），底部还挂着 std::thread 启动链——这是"这帧栈属于一条 std::thread"的身份证明；case B 的横幅 "terminate called without an active exception" 点明没有异常在飞，~thread 帧与析构业务行相邻。对照项目 21：SIGSEGV 的 * 线程 bt 顶就是案发行，SIGABRT 的 * 线程 bt 顶是投递帧——案发行要往链的中部读。

## Background

单线程的未捕获异常（项目 15）链路短：`__cxa_throw` 找不到 catch 就调 terminate，bt 一屏读完。多线程把问题拆成两半：抛异常的是 worker，等待结果的是主线程——谁被处决、terminate 链长在谁的栈上、另一个线程定格在哪，都要靠 core 回答。

另一类崩溃连异常都没有：`std::thread` 对象析构时 joinable() 还是 true（忘了 join/detach），析构函数按标准规定主动调 terminate。它不像异常那样"在飞"——横幅会如实说 without an active exception。

本实验把两类终止的 core 摆在一起，教多线程 SIGABRT 的读链方法：先跳投递帧，再认 terminate 链长在哪条线程，最后落到案发行。

## What

线程边界规则：异常的处理（两阶段展开找 catch）只在本线程的栈上进行，跨线程没有协议通道。worker 里 throw 时，本线程栈上找不到 handler，terminate 就在抛出线程被调——主线程哪怕写满 try/catch 也帮不了它（验证：给 main 的 stage_a_run() 调用包上 try/catch，重跑 ./run.sh crash，横幅一字不变）。

joinable 纪律：std::thread 析构时若 joinable()==true，标准规定 ~thread() 调 std::terminate——不是未定义行为，是确定的处决。joinable 的三种归宿见 Q2。

与项目 21 的结构对照：

| 维度 | 21 · C 版 SIGSEGV | 22A · SIGABRT（异常） | 22B · SIGABRT（析构） |
|:---|:---|:---|:---|
| * 标记的线程 | 肇事 worker（真凶，info threads 指认） | 肇事 worker（terminate 链所在） | 主线程（析构者） |
| bt 顶 | 案发行（:16 解引用 NULL） | 投递帧（pthread_kill/raise/abort） | 投递帧（同左） |
| 案发行位置 | bt #0 顶格 | 链中部 #8（boom_worker :41 throw 行） | 链中部 #9（launch_and_forget :81 析构行） |
| 链底身份帧 | 无（pthread 裸线程） | std::thread 启动链（_M_run → 启动入口 → start_thread） | 无（主线程自己的栈） |
| 全景里的清白线程 | join 等待 + 2×usleep | join 等待 + 2×usleep（同 21） | sleeper 的 usleep |

thread apply all bt 的读法差异：21 的真凶 bt 短，顶行即案发行；22A 的真凶 bt 长出一段启动链（#9-#16），案发行沉到中部。SIGSEGV 崩在事发点，SIGABRT 崩在处决点——两个信号 bt 顶的语义不同。

shared_ptr 跨线程竞态（讲解，不收演示）：同一个 shared_ptr 实例被多线程无锁读写时，控制块的原子计数保不住实例指针本身——读方可能拿到半写的裸指针（use-after-free），两个写方同时 reset 会 double destroy（abort）。诚实预期：这类竞态会崩，但崩点与时序非确定——可能崩在 operator delete、可能崩在使用点、也可能侥幸不崩——不保证每次产 core，演示不可复现，本清单不收。防护三选一：跨线程传 per-thread 副本（值传递）、mutex 保护实例访问、C++20 std::atomic<std::shared_ptr<T>>。

终止链全景图：

![C++ 线程崩溃：两个 terminate 入口（异常边界/joinable 析构）→ abort → SIGABRT core → thread apply all bt 认链断案](images/cpp_mt_crash.svg)

上图怎么读：主路径从 case A 出发——boom_worker 抛出无人接住的异常 → 线程边界 terminate → abort → SIGABRT core 定格全员；case B 的 ~thread 析构节点汇入同一个 core。断案卡强调 thread apply all bt 的读法：先认 terminate 链在哪条线程，再沿链找案发行。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/22_cpp_mt_crash/images/cpp_mt_crash.html)
> （或本地打开 [`images/cpp_mt_crash.html`](images/cpp_mt_crash.html)）。

## When to Use

三件事发生时，本案的读链方法直接用：

- 服务崩了、exit 134、stderr 一句 terminate——先跳 bt 顶的投递帧，认 terminate 链长在哪条线程
- stderr 说 without an active exception——直接查"哪个 thread 对象带着 joinable 状态析构了"
- review 线程代码——异常边界规则（Q1）与 joinable 三归宿（Q2）是两道检查项

什么时候不需要：异常有 try/catch 全覆盖且线程对象全部 join/detach 的代码；只关心哪个线程崩而不关心 C++ 运行时链的，用项目 21 的三步法即可。

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器。

**第一步：两 case 各自真实崩溃**（`./run.sh crash`）：

```text
=====> [crash-a] case A：worker 抛异常无人捕获 → std::terminate → abort
  ✅ A：exit 134，core 落盘（25M，全线程快照）
  ✅ A stderr：what() 是抛出的那个异常（worker boom #3: order=42）——异常遗言随横幅落在 stderr
  ---- case A 程序自述与 terminate 消息（stderr 原文） ----
  │ A: main 起 3 个 worker（2 正常 + 1 肇事），无人 catch
  │ worker1: working 0
  │ worker2: working 0
  │ terminate called after throwing an instance of 'std::runtime_error'
  │   what():  worker boom #3: order=42
  ...（bash 一行 Aborted (core dumped) 播报，略）...

=====> [crash-b] case B：joinable 线程被析构 → "terminate called without an active exception"
  ✅ B：exit 134，core 落盘（8.6M）
  ✅ B stderr 横幅：terminate called without an active exception（析构时没有异常在飞）
  ---- case B 程序自述与 terminate 消息（stderr 原文） ----
  │ B: t 已启动（joinable=1），main 既不 join 也不 detach
  │ sleeper2: sleeping 0
  │ B: main 忙完了 —— 即将离开作用域，t 将带着 joinable 状态析构
  │ terminate called without an active exception
```

**第二步：bt 认链断案**（`./run.sh analyze`）：

```text
=====> [bt-a] case A：terminate 链 bt —— 链在肇事 worker 栈上，底部挂着启动链
  │ #7  __cxa_throw () from /lib/aarch64-linux-gnu/libstdc++.so.6
  │ #8  boom_worker (order=3, qty=42) at cpp_mt_crash.cpp:41
  │ #13 std::thread::_State_impl<...>::_M_run (this=...) at /usr/include/c++/13/bits/std_thread.h:244
  │ #14 ?? () from /lib/aarch64-linux-gnu/libstdc++.so.6
  │ #15 start_thread (arg=0x0) at ./nptl/pthread_create.c:447
  ✅ std::thread 启动入口：#14 ?? () from /lib/aarch64-linux-gnu/libstdc++.so.6

=====> [all-bt-a] case A：thread apply all bt —— 哪条线程驮着 terminate 链
  │ Thread 4 (Thread 0x... (LWP 16)): #3 __pthread_clockjoin_ex ... #5 stage_a_run () at cpp_mt_crash.cpp:52
  │ Thread 3 (Thread 0x... (LWP 18)): #3 normal_worker (id=2) at cpp_mt_crash.cpp:28
  │ Thread 2 (Thread 0x... (LWP 17)): #3 normal_worker (id=1) at cpp_mt_crash.cpp:28
  │ Thread 1 (Thread 0x... (LWP 19)): #8 boom_worker (order=3, qty=42) at cpp_mt_crash.cpp:41
  ✅ terminate 链长在：Thread 1 (LWP 19) —— 抛异常的 worker（认 LWP 号，不认 Thread 序号）

=====> [bt-b] case B：~thread 析构链 bt —— terminate 长在析构线程的栈上
  │ #8  std::thread::~thread (this=..., __in_chrg=<optimized out>) at /usr/include/c++/13/bits/std_thread.h:173
  │ #9  launch_and_forget (id=2) at cpp_mt_crash.cpp:81
  │ #10 stage_b_run () at cpp_mt_crash.cpp:84
  ✅ B：~thread(std_thread.h:173) → launch_and_forget(:81)——没有异常在飞，栈从未展开，帧全在
```

诚实预期：完整 17 帧见 logs/bt_a.txt、12 帧见 logs/bt_b.txt，两案全景（4+2 线程）存档 logs/all_bt.txt。

地址与 LWP 号随 ASLR 每次运行不同；Thread 序号也可能互换——对账一律认 (LWP n)。stderr 里 sleeper2 的行出现在横幅前或后不定（两线程并发输出）。#5/#14 的 ?? 帧是 libstdc++ 内部帧，启动入口那帧的身份见 How It Works。手动 gdb 时还会看到 exec file is newer than core file（analyze 重编译所致）与 pthread_kill.c: No such file or directory 两行警告，属正常。

## How It Works

### case A：17 帧的五段读法

容器里 `gdb -q build/cpp_mt_crash cores/a/core`（transcript 逐字来自真实会话；地址每次不同）：

```text
#0  __pthread_kill_implementation (threadid=..., signo=6, ...) at ./nptl/pthread_kill.c:44
#3  __GI_abort () at ./stdlib/abort.c:79
#4  __gnu_cxx::__verbose_terminate_handler() () from /lib/aarch64-linux-gnu/libstdc++.so.6
#6  std::terminate() () from /lib/aarch64-linux-gnu/libstdc++.so.6
#7  __cxa_throw () from /lib/aarch64-linux-gnu/libstdc++.so.6
#8  boom_worker (order=3, qty=42) at cpp_mt_crash.cpp:41
#9  std::__invoke_impl<void, void (*)(int, int), int, int> (...) at invoke.h:61
#13 std::thread::_State_impl<std::thread::_Invoker<...> >::_M_run (this=...) at std_thread.h:244
#14 0x0000ffffb9e51ae0 in ?? () from /lib/aarch64-linux-gnu/libstdc++.so.6
#15 start_thread (arg=0x0) at ./nptl/pthread_create.c:447
#16 thread_start () at ../sysdeps/unix/sysv/linux/aarch64/clone.S:79
```

五段读法：#0-#3 投递帧（abort 经 raise 发 SIGABRT，跳过）→ #4-#6 terminate 处理链 → #7 __cxa_throw（抛出入口）→ #8 业务行（throw 点）→ #9-#16 启动链。

#7 与 #8 相邻：terminate 从 __cxa_throw 里被调出——抛出线程上找不到任何 handler，栈从未展开（与项目 15 同形）。#8 的参数栏连业务数值都在，验证方法：`thread 1` 后 `frame 8`、`p order` 读帧变量。

启动链是 std::thread 的身份证明：#13 _M_run 是 std_thread.h 里模板实例化的业务侧入口；#14 的 ?? 帧是 libstdc++ 的线程启动入口——ubuntu 24.04 的 libstdc++.so.6 不导出 execute_native_thread_routine 符号（验证：`nm -D /lib/aarch64-linux-gnu/libstdc++.so.6 | grep execute` 无输出），gdb 显示 ??；它夹在 _M_run 与 start_thread（pthread_create.c）之间，身份由调用链唯一确定。项目 15 的主线程案没有这几帧——main 的栈底是 __libc_start_main：同一条终止链，两种线程出身。

### case B：12 帧的析构链读法

```text
#6  std::terminate() () from /lib/aarch64-linux-gnu/libstdc++.so.6
#7  std::__terminate () at /usr/include/aarch64-linux-gnu/c++/13/bits/c++config.h:322
#8  std::thread::~thread (this=..., __in_chrg=<optimized out>) at std_thread.h:173
#9  launch_and_forget (id=2) at cpp_mt_crash.cpp:81
#10 stage_b_run () at cpp_mt_crash.cpp:84
#11 main (argc=2, argv=...) at cpp_mt_crash.cpp:97
```

#8 的 std_thread.h:173 正是 `if (joinable())` 那一行（验证：`sed -n '172,174p' /usr/include/c++/13/bits/std_thread.h`）；#9 指回业务代码的析构点（launch_and_forget 的函数末尾）。与 case A 不同，这条链上没有 __cxa_throw——没有异常在飞，terminate 是析构函数的主动处决，所以横幅说 without an active exception。

两案全景（thread apply all bt）都在 logs/all_bt.txt：A 的 terminate 链在肇事 worker（其余 3 线程：main 停 join、2 个正常 worker 停 usleep）；B 的链在主线程（sleeper 停 usleep）。abort 是进程级死亡——sleeper 没惹事也陪葬在快照里。

## Pitfalls & Q&A

- **现象：bt 的 #5/#14 是 `?? ()`**。libstdc++ 内部帧没有导出符号。解法：主链认 #6 terminate / #7 __cxa_throw / #8 业务行（A 案）；#14 的身份由"夹在 _M_run 与 start_thread 之间"确定。
- **现象：Thread 序号与创建顺序对不上**。gdb 的 Thread 编号既不是创建顺序也不按 LWP 排（实测肇事 worker 是 Thread 1、main 是 Thread 4）。解法：对账一律认 (LWP n)。
- **现象：stderr 里 terminate 横幅和 worker 输出交错**。stdout/stderr 都无缓冲直写。解法：断言只认横幅文本本身，行序不作依据。

**Q1：为什么异常不能跨线程传播？** 两阶段展开（phase 1 找 handler、phase 2 沿本线程栈跑析构）都是栈内动作，协议没有跨线程通道；线程入口就是边界——栈走完还没找到 catch，terminate 在抛出线程被调。主线程的 catch 与 worker 的异常互不相干是标准保证；实测验证：给 main 包 try/catch 重跑 crash，横幅不变。

**Q2：joinable 状态的三种归宿？** join（等完，正常收场）、detach（放手，风险见 Q4）、都不做——析构时 terminate（本案 B）。生产代码用 RAII 包装兜底：C++20 std::jthread 析构自动 request_stop + join；更早的标准自写 scoped_thread（构造收 thread、析构 join）。std::thread 从不替你 join——它把选择权留给你，把遗忘的代价定成 terminate。

**Q3：case B 的横幅为什么说 without an active exception？** __verbose_terminate_handler 按调用时有无异常在飞选措辞：case A 的 terminate 由 __cxa_throw 调出，异常正卡在无人处理的状态（横幅带类型名与 what()）；case B 的 terminate 由 ~thread() 主动调出，当时没有任何异常在展开——横幅如实报告"处决不是异常引起的"。两条横幅是 A/B 案的第一指纹。

**Q4：detach 的正确打开方式？** detach 前先移交生命周期：线程函数只碰值传递的参数、或由共享所有权对象持有的资源，绝不引用调用方栈上的对象。detach 后无法再 join，进程退出也不等它——main 返回后的静态销毁仍可能与 detached 线程竞速。生产上优先 join 或 jthread，detach 是确认"线程自含、生命周期天然长于调用方"之后的手段。
