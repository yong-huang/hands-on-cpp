# 15 · 未捕获异常：SIGABRT core 里的遗言挖掘

> 异常无人捕获时，C++ 运行时的处置是一条确定的终止链：`__cxa_throw` 发现无人接住 → `std::terminate` → `abort` → SIGABRT → core。本实验抛出一个**动态拼接**的业务异常（消息含余额与金额，编译期不存在于 .rodata），真实崩出 core；bt 里 `__cxa_throw` 与业务行相邻——throw 帧就在链上，不用穿墙。遗言挖掘给出两条通路：gdb 直读 .rodata 的格式串副本（LOAD 表换算地址），堆上的异常对象副本经 strings 定位 + LOAD 换算后 gdb 同样能直读——两把工具是接力关系。

## Background

异常路径的崩溃现场有个特殊困难：抛出的那一刻，异常对象（连着消息文本）是运行时在堆上构造的临时物——它不在 .rodata 里，不出现在源码常量中，栈帧里也搜不到名字。

日志齐全的服务还能翻 stderr（`terminate called after throwing...`），但 stderr 常被日志系统轮转吞掉；只剩一个 core 时，"异常说了什么"就像死者的遗言——需要专门的挖掘手法。

本实验把遗言挖出来，并顺带回答一个更基本的问题：SIGABRT 的 core 和 SIGSEGV 的 core 断案方式差在哪（答案：终止链自带"报错理由"，bt 不需要穿墙）。

## What

未捕获异常的处置链由 C++ 运行时（Itanium ABI 的 `__cxa_*` 系列函数）执行：throw 时运行时接管控制流，沿调用栈反向找匹配的 catch；找不到就调 `std::terminate()`，默认处理器打印异常消息后调 `abort()`——SIGABRT、core、一切定格。

两条取证通路对应异常消息的两个副本：

| 副本 | 位置 | 何时存在 | 取证手段 |
|:---|:---|:---|:---|
| 格式串 | .rodata（编译期字面量） | 永远在 | gdb `x/s` 直读（LOAD 表换算地址） |
| 拼接后的完整消息 | 堆上的异常对象（运行期构造） | throw 后到进程终止 | `strings -t x core` 文件级取证 |

可以把异常对象想成一封打印出来贴在墙上的遗书：正文（动态消息）只此一份，贴在堆上。

但和遗书不同的是，进程死亡时堆页会被 core 整页拓印——遗书内容其实进了档案（core 文件），只是 gdb 一开始不知道它在哪——strings 的文件偏移经 LOAD 表换算出地址后，gdb 照样能直读。

从 throw 到取证的全链：

![未捕获异常终止链：throw → __cxa_throw → terminate → abort → SIGABRT core，遗言经 strings 与 LOAD 表换算取证](images/uncaught.svg)

上图怎么读：主路径是终止链的四步——throw（业务行）→ __cxa_throw 无人接住 → terminate → abort → SIGABRT core。取证卡强调 bt 的读法（#7 __cxa_throw 与 #8 业务行相邻）与遗言的两条通路。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/15_uncaught_exc/images/uncaught.html)
> （或本地打开 [`images/uncaught.html`](images/uncaught.html)）。

## When to Use

三件事发生时，本案的终止链与遗言挖掘直接用：

- 服务崩了、退出码 134、stderr 只剩一句 terminate——bt 回溯 throw 业务行 + 消息复活
- 异常消息带动态业务数值（金额/单号），日志被轮转——strings 从 core 里找回原文
- review 异常路径——理解"没人接住"的代价与 terminate 处理器的自定义空间

什么时候不需要：catch 块齐全且异常路径有测试的代码；需要自定义 terminate 处理器的场景用 `std::set_terminate`（见 Q3），不属于本案范围。

| 崩溃形态 | bt 特征 | 本案对应 |
|:---|:---|:---|
| SIGABRT + terminate 链 | #7 __cxa_throw 紧邻业务帧 | 未捕获异常（本案） |
| SIGABRT + malloc_printerr 链 | 堆检测消息 | 项目 10/11 |
| SIGABRT + __stack_chk_fail | 保护器拦截 | 项目 7 案 C |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器。

**第一步：真实触发未捕获异常**（`./run.sh crash`）：

```text
=====> [crash] 未捕获异常：std::terminate → abort → SIGABRT 真实生成 core
  ✅ exc：exit 134，core 落盘
  ✅ stderr 横幅：terminate called after throwing an instance of 'std::runtime_error'
  ---- 程序自述与 terminate 消息（stderr 原文） ----
  │ main: 开始转账（将抛出未捕获异常）
  │ terminate called after throwing an instance of 'std::runtime_error'
  │   what():  insufficient funds: balance=100, amount=250
  ...（bash 一行 Aborted (core dumped) 播报，略）...
```

**第二步：bt 终止链 + 遗言挖掘**（`./run.sh analyze`）：

```text
=====> [analyze] bt 全链：terminate 链 + 业务回溯（能不能看到 throw 帧？）
  │ ...（gdb 前导 4 行与 #0-#3 投递帧略；#5 为无名内部帧；地址段随 ASLR 每次运行不同，完整 10 帧见 logs/bt.txt）...
  │ #4  __gnu_cxx::__verbose_terminate_handler() () from /lib/aarch64-linux-gnu/libstdc++.so.6
  │ #6  std::terminate() () from /lib/aarch64-linux-gnu/libstdc++.so.6
  │ #7  __cxa_throw () from /lib/aarch64-linux-gnu/libstdc++.so.6
  │ #8  withdraw (balance=100, amount=250) at uncaught.cpp:12
  │ #9  main (argc=1, argv=0xffffc1f5be38) at uncaught.cpp:20
  ✅ 业务回溯：uncaught.cpp:12 —— 异常从这一行起飞（bt 能看到 throw 帧本身）

=====> [bequest] 遗言挖掘：strings + readelf 把消息从 core 文件里找回来
  │    2e40 insufficient funds: balance=%d, amount=%d
  │   17368 insufficient funds: balance=100, amount=250
  │   81c28 insufficient funds: balance=100, amount=250
  ✅ 两份运行期拷贝都在 core 里：格式串在 .rodata，完整消息在堆（异常对象）与栈（snprintf 缓冲）的副本里
  │ 0xaaaacaf50e40:	"insufficient funds: balance=%d, amount=%d"
  ✅ 文件偏移 → 虚拟地址换算成功：gdb 直读 .rodata 里的格式串副本
```

诚实预期：三份 strings 命中里，0x2e40 是 .rodata 的格式串（编译期就有，`%d` 占位）。

0x17368 是堆上异常对象的字符串副本（偏移多次运行稳定）；第三处是栈上 snprintf 缓冲 `msg[80]` 的副本——栈地址随 ASLR 每次运行不同，这个偏移每次都变。业务数值 `balance=100, amount=250` 只在运行期副本里，.rodata 的 `%d` 格式串里没有。

gdb 能按 LOAD 表换算读 .rodata 副本；堆/栈副本经同一套换算后也能 x/s 直读（见 How It Works）。g++ 的 unused parameter 警告与载入 core 的 pthread_kill.c warning 属正常。

## How It Works

### 手动断案：bt 逐帧通读与遗言挖掘

对 exc 的 core 手动走一遍（transcript 逐字来自真实会话；地址每次运行不同）。容器里执行 `gdb -q build/uncaught cores/exc/core`：

**bt 通读终止链**：

```text
#3  0x0000ffffafee7e00 in __GI_abort () at ./stdlib/abort.c:79
#4  __gnu_cxx::__verbose_terminate_handler() () from /lib/aarch64-linux-gnu/libstdc++.so.6
#5  ?? () from /lib/aarch64-linux-gnu/libstdc++.so.6
#6  std::terminate() () from /lib/aarch64-linux-gnu/libstdc++.so.6
#7  __cxa_throw () from /lib/aarch64-linux-gnu/libstdc++.so.6
#8  withdraw (balance=100, amount=250) at uncaught.cpp:12
#9  main (argc=1, argv=0xffffc1f5be38) at uncaught.cpp:20
(gdb)
```

与 SIGSEGV 案最大的不同：**#7（__cxa_throw）与 #8（throw 的业务行）相邻**。

异常机制在 throw 点发现无人接住就直接进 terminate，控制流没有离开业务栈，帧全在。#8 的参数栏（balance=100, amount=250）连业务数值都还在。

**遗言挖掘通路一：strings 文件级取证**。core 文件是内存页的逐页拓印，异常对象所在的堆页在崩溃瞬间被完整写入：

```text
$ strings -t x cores/exc/core | grep insufficient
   2e40 insufficient funds: balance=%d, amount=%d        ← .rodata 的格式串（编译期）
  17368 insufficient funds: balance=100, amount=250      ← 堆上异常对象的完整消息（运行期）
```

两行的差别就是"遗言"的证明：`%d` 版本是源码里的字面量，`balance=100, amount=250` 版本只在运行时诞生——它是异常对象在堆上的存在证明。

**遗言挖掘通路二：gdb 直读 .rodata 副本**。strings 给出的文件偏移（0x2e40）经 `readelf -lW` 的 LOAD 表换算成虚拟地址（0xaaaa…0e40），gdb 直读：

```text
(gdb) x/s 0xaaaacaf50e40
0xaaaacaf50e40:	"insufficient funds: balance=%d, amount=%d"
(gdb)
```

这条通路验证"文件偏移 ↔ 虚拟地址"的换算方法（LOAD 表就是映射说明书），注意它读到的是格式串——业务数值的堆/栈副本经同一套换算后 gdb 也能直读。真正的难点是**找地址**：运行期副本没有符号，strings 先行定位。两把工具是接力关系。

### 终止链的每一环

`__cxa_throw`（Itanium ABI 的抛出入口）先在堆上为异常对象分配空间、构造它，然后沿两阶段协议找 catch：第一阶段反向扫描有无匹配的处理块，第二阶段才真正展开栈执行清理。

本案第一阶段就没找到匹配，直接调 `std::terminate()`；默认处理器 `__verbose_terminate_handler` 打印 stderr 两行（类型名 + what()），然后 abort。catch 块齐全时这一切不会发生——异常路径的代码评审（review）价值正在于此。

## Pitfalls & Q&A

- **现象：bt 的 #5 是 `?? ()`（libstdc++ 内部无名帧）**。__cxa_throw 与 terminate 之间的内部帧没有导出符号。解法：认准 #6 terminate / #7 __cxa_throw / #8 业务行这条主链，无名帧跳过即可。
- **现象：`p e` 报 No symbol 或读到无关内存**。异常对象是 throw 语句构造的临时物，不是具名局部变量；且崩溃时它由运行时持有。解法：遗言走 strings 文件级取证（本案通路一），不要指望符号表里有它。
- **现象：SIGABRT 的 bt 顶部比 SIGSEGV 多几层投递帧**。abort 经 raise → pthread_kill 发信号，与项目 10 的堆消息链同构。解法：主链认 `terminate → __cxa_throw → 业务行`，投递帧（#0~#3）跳过。

**Q1：为什么 bt 能看到 throw 帧，而 SIGSEGV 案有时崩点在千里之外？** 未捕获异常的终止发生在 throw 点（控制流没离开业务栈）；堆破坏的崩溃延迟到元数据被读时。两者 bt 都完整，但"崩点=案点"仅在异常案成立。

**Q2：动态消息的堆副本，gdb 里怎么定位？** 它没有符号——先 `strings -t x core` 找到文件偏移，再按 LOAD 表换算成虚拟地址（How It Works 的完整演示），gdb 即可 `x/s` 直读。调试期更简单：`catch throw` 在 throw 点断住，异常对象地址直接有效。

**Q3：terminate 处理器能自定义吗？** 能：`std::set_terminate(handler)`——生产服务常用它把异常上下文写日志再 abort，等于在遗言产生前抢录一段。自定义处理器仍必须终止进程（返回即再抛 terminate），core 照常生成。

**Q4：`throw;`（无操作数重抛）在 core 里长什么样？** 与本案同链（terminate → abort），但 bt 的业务帧是重抛点的帧——异常对象不变，重抛走 `__cxa_rethrow` 帧——原始 throw 点与重抛点由 bt 里这两个帧名区分。
