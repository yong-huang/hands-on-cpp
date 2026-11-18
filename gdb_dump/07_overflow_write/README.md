# 07 · 数组越界读写：崩溃点 ≠ 案发现场

> off-by-one（循环边界多走一步的差一错误）是生产代码里最常见的越界形态，它的麻烦在于：**越界写本身不崩，崩在别处**。
>
> 本实验造三案并排断案：金丝雀案（越界踩坏邻居变量，崩在检测点）、替死鬼案（越界写坏下游指针，崩在路过函数）、保护器案（同一源码交给 gcc 默认的金丝雀防线，SIGABRT 拦截）。
>
> 三份真实 core（core dump，进程崩溃时操作系统转储的内存快照文件）里用"脏值签名"把案发行从崩溃点回指出来，落实"崩溃点 ≠ 案发现场"的两层结论。

## Background

查越界崩溃最容易犯的错：bt（backtrace，回溯——调试器打印的函数调用链，每行一层，#0 是崩溃时正在执行的最顶层）指到哪个函数就修哪个函数。

崩溃在 `sink` 里，你把 `sink` 检查一遍没问题；崩溃在 `__stack_chk_fail`，你连源码行都找不到。

没有"两层结论"意识时，这类案子要么修错地方，要么被 stack smashing（栈被砸——保护器发现核对值被改写后打印的报错）横幅吓住无从下手。

栈溢出保护器（stack protector，编译器在每个函数的栈帧——函数一次调用在栈上占用的内存区——里插入一个专用核对值的防护机制）的普及让裸奔（不开保护器编译）越界越来越罕见。

这个核对值俗称金丝雀，得名于矿工带金丝雀下井探毒气：它先出事就报警。保护器也带来新困惑：`*** stack smashing detected ***` 这行横幅到底对应源码哪里？答案仍要靠 core 里被踩脏的值来回指——本实验把"裸奔版"与"保护版"并排崩给你看。

## What

越界写（out-of-bounds write）是对数组合法范围之外槽位的写操作。栈帧里局部变量紧挨着排布，`arr[4]` 落笔的位置不是"虚空"，而是**邻居的槽位**——可能是别的变量（金丝雀案）、可能是保存的返回地址、也可能是编译器插的金丝雀哨兵（保护器案）。

断案框架是两层结论：

| 层 | 回答的问题 | core 里的证据 |
|:---|:---|:---|
| 崩溃点 | 崩在哪？ | bt #0 的函数与行号 |
| 案发现场 | 谁写坏的？ | 被踩脏的值 + 它指向/对应的写入语句 |

可以把越界写想成往邻居家院子扔垃圾：扔的人（案发现场）若无其事，被扔的邻居（崩溃点）跳起来报警。

但和扔垃圾不同的是，垃圾上可以刻名字——本实验故意写出一个签名值 `0x5a5a5a5a5a5a5a5a`，谁的槽位出现签名，谁就被踩，且回指链完整闭合。

三案并排的证据流：

![越界写三案对照：金丝雀案崩在检测点、替死鬼案崩在下游、保护器案 SIGABRT，全部回指两层结论](images/overflow_write.svg)

上图怎么读：三条泳道是三案的取证路径——案 A 的 core 给出 guard = 40（恰好是 arr[4] 按循环公式写下的值）、案 B 的 core 给出 p = 0x5a5a… 签名且 `&arr[4]` 与 `&p` 同址、案 C 被 `__stack_chk_fail` 拦下。

三条证据流汇入同一个"两层结论"：崩溃点看 bt #0，案发行由脏值回指。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/07_overflow_write/images/overflow_write.html)
> （或本地打开 [`images/overflow_write.html`](images/overflow_write.html)）。

## When to Use

两层结论方法论在这些时候是刚需：

- 崩溃点所在的函数"看起来无辜"——bt #0 只是第一落点，真凶要靠脏值回指
- 横幅报 stack smashing detected 却定位不到源码行——保护器只拦不指认，回指靠 core
- 评审（review）循环边界代码——理解"少写一个 `=`"如何演变成千里之外的崩溃

什么时候不需要：越界读（不脏别人，只泄露自己）、有 ASan（AddressSanitizer，编译时加 -fsanitize=address 的内存错误检测器）的开发期构建（错误当场拦截并直接指认，无需人工回指）。

| 崩溃形态 | 定性 | 本实验对应 |
|:---|:---|:---|
| 崩在检测点（主动判空/断言） | 金丝雀案：脏值指认真凶 | 案 A |
| 崩在路过函数（脏指针/脏返回地址） | 替死鬼案：签名回指 | 案 B |
| SIGABRT + stack smashing 横幅 | 保护器案：防线拦截 | 案 C |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器。

案 A/B 编译时特意加 `-fno-stack-protector`（看裸奔行为），案 C 用默认保护器——同一份源码，两种命运。

**第一步：三案各自真实崩溃**（`./run.sh crash`）：

```text
=====> [crash] 三案各自真实崩溃：A 金丝雀(139) / B 替死鬼(139) / C 保护器(134 SIGABRT)
  ✅ guard：exit 139（金丝雀被踩 → 检测点主动崩）
  ✅ sink：exit 139（脏指针递进下游函数才崩）
  ✅ protected：exit 134（glibc 金丝雀拦下越界，SIGABRT）
  ---- 保护器案的横幅 ----
  │ *** stack smashing detected ***: terminated
```

诚实预期：案 A/B 死于 SIGSEGV（段错误——访问了无权限的内存；exit 139 = 128+11），案 C 死于 SIGABRT（abort 信号——进程被主动终止；exit 134 = 128+6）——同一份源码两种信号，差别只在编译开关。

bash 会打印三行 `Segmentation fault`/`Aborted (core dumped)` 播报（案 A/B 各一条、案 C 的 Aborted 一条），属正常。

glibc 是 GNU C 运行时库（Linux 上 C 程序默认链接的 C 库），案 C 的金丝雀核对就发生在它的 __stack_chk_fail 里。

gcc 的 `-Wunused-but-set-variable` 警告（arr 被写没被读——那正是越界写案的典型气味）每轮构建出现 3 块：sink 一条、guard 源码因同时编裸奔版与保护版是两条；`./run.sh all` 里 crash 与 analyze 各构建一次，整套警告出现两轮。

**第二步：三案取证**（`./run.sh analyze`）。案 A 的 core（bt + info locals）：

```text
=====> [analyzeA] 案 A：bt 定位检测点，脏值指认真凶（越界写本身不崩）
  ...（gdb 加载 core 的头部提示行略；同一帧由启动信息与 bt 各打印一次，重复行保留）...
#0  0x0000aaaae7d207f0 in process (n=4) at guard_canary.c:12
12	        *(int *)0 = 1;                  /* ← 崩溃点：金丝雀死了，主动定格现场 */
#0  0x0000aaaae7d207f0 in process (n=4) at guard_canary.c:12
#1  0x0000aaaae7d20810 in main () at guard_canary.c:17
arr = {0, 10, 20, 30}
guard = 40
  ✅ 案 A：guard = 40（十进制，hex 即 0x28）——脏值恰好等于 arr[4]=i*10 的落笔，指认越界写
```

案 B 的 core（p 的脏签名直接写在 bt #0 上）：

```text
=====> [analyzeB] 案 B：崩溃在 sink，真凶在 shooter —— 崩溃点 ≠ 案发现场
  ...（gdb 加载 core 的头部提示行略；同一帧由启动信息/bt/frame 各打印一次，重复行保留）...
#0  0x0000aaaacb54077c in sink (p=0x5a5a5a5a5a5a5a5a) at sink_shooter.c:7
7	    *p = 7;                             /* ← 崩溃在这里：p 已是脏值 */
#0  0x0000aaaacb54077c in sink (p=0x5a5a5a5a5a5a5a5a) at sink_shooter.c:7
#1  0x0000aaaacb54081c in shooter () at sink_shooter.c:17
#2  0x0000aaaacb540834 in main () at sink_shooter.c:21
p = 0x5a5a5a5a5a5a5a5a
  ✅ 案 B：#0 崩在 sink（路过型帧）
  ✅ 案 B：frame 1（shooter）的 p 已是 5a5a 签名脏值 —— 案发行锁定 arr[i] 循环
```

案 C 的 core（保护器的拦截链）：

```text
=====> [analyzeC] 案 C：glibc 金丝雀的现代防线 —— 崩在 __stack_chk_fail
  ...（gdb 头部与 pthread_kill/raise/abort 等内部帧，略）...
#6  0x0000ffffb1d79264 in __stack_chk_fail () at ./debug/stack_chk_fail.c:24
#7  0x0000aaaae9ab0930 in process (n=4) at guard_canary.c:14
  ✅ 案 C：bt 显示 __stack_chk_fail → abort 链，横幅与 core 互相印证
```

诚实预期：函数名、行号（guard_canary.c:12 / sink_shooter.c:7）、签名值 0x5a5a… 稳定可复现；地址每次运行不同。

案 C 的 bt 里可能多一行找不到 pthread_kill.c 源码的 warning（gdb 读不到 glibc 内部源码，无害）；各输出块均为节选，脚本 ⚠️ 提示行与 gdb 头部行已略。

案 A 的 guard 脏值=40 是循环公式 `i*10` 在 i=4 的落笔——这个"脏值即答案"的设计是刻意的，生产现场的脏值没有这么配合，但回指方法一致。

## How It Works

### 手动断案全流程：签名值的完整回指链

对 sink 案手动走一遍（transcript 逐字来自真实会话；地址每次运行不同）。

gdb（GNU 调试器）的 `-q`（quiet）只省版权头；其后两个参数分别是可执行文件（提供函数名/行号等符号）与 core 文件（提供崩溃现场），两者合起来才还原现场。容器里执行 `gdb -q build/sink_shooter cores/sink/core`：

**bt 一眼看穿两层**：

```text
Program terminated with signal SIGSEGV, Segmentation fault.
#0  0x0000aaaacb54077c in sink (p=0x5a5a5a5a5a5a5a5a) at sink_shooter.c:7
7	    *p = 7;                             /* ← 崩溃在这里：p 已是脏值 */
(gdb) bt
#0  0x0000aaaacb54077c in sink (p=0x5a5a5a5a5a5a5a5a) at sink_shooter.c:7
#1  0x0000aaaacb54081c in shooter () at sink_shooter.c:17
17	    sink(p);                            /* 把（可能已脏的）指针递下去 */
(gdb)
```

崩溃点：sink 第 7 行。但参数栏已经把答案递到脸上：`p=0x5a5a5a5a5a5a5a5a`——这不是任何合法地址，是**人为签名**。0x5a 的重复模式在 core 里一眼可辨，回指 shooter 的 `arr[i] = 0x5a5a…` 循环。

**`frame 1` 回到案发层，看全局**：

```text
(gdb) frame 1
#1  0x0000aaaacb54081c in shooter () at sink_shooter.c:17
17	    sink(p);                            /* 把（可能已脏的）指针递下去 */
(gdb) info locals
arr = {6510615555426900570, 6510615555426900570, 6510615555426900570, 
  6510615555426900570}
p = 0x5a5a5a5a5a5a5a5a
(gdb)
```

案发现场全景：arr 四个槽位全是 6510615555426900570——十进制的 0x5a5a5a5a5a5a5a5a（`info locals` 按十进制显示，循环写的签名原样躺在里面）；紧挨着，p 也成了签名值。

**arr[4] 的落笔写穿了 p**。

**同址实锤：`&arr[4]` 与 `&p` 打出同一个地址**：

```text
(gdb) print &arr[4]
$1 = (long *) 0xffffe65ff240
(gdb) print &p
$2 = (long **) 0xffffe65ff240
(gdb)
```

两个表达式求值出**同一个地址**（0xffffe65ff240）：arr[4] 的槽位就是 p 本身——"越界一步正好踩进邻居指针"从推测变成可打印的实锤。

两层结论至此闭合：崩溃点 sink_shooter.c:7（sink 的 `*p = 7`），案发现场 shooter 的 for 循环（`i <= 4` 的 off-by-one）；修复落在案发行（`i < 4`），动崩溃行毫无意义。

### 案 A 与案 C：同一份源码的两种命运

案 A（裸奔）里 arr[4] 踩的是 guard：循环写入值 40（`i*10` 的 i=4 项），info locals 显示 `guard = 40`。

脏值即循环公式的答案，指认干净利落。

随后代码里的金丝雀检查 `*(int *)0 = 1` 主动定格现场，所以崩溃点是第 12 行的检测点而非第 9 行的写入点。

主动崩溃让"崩在哪"与"错在哪"分离，这正是金丝雀模式的设计意图。

案 C（默认编译）里 gcc 的 `-fstack-protector-strong` 在每个有数组的栈帧里插入自己的哨兵（放在局部数组与返回地址之间），函数返回前核对哨兵：arr[4] 先砸中哨兵，返回时核对失败，`__stack_chk_fail` → abort → SIGABRT（134）。

横幅与 core 里的 abort 链互相印证。保护器的价值是**把静默破坏变成确定性拦截**，但拦截点在函数出口，真凶指认仍要回 core 取脏值。

### 为什么案 B 裸奔时不加金丝雀检查也能崩

shooter 的 p 被踩后值变成 0x5a5a…——一个未映射的大地址。把它递给 sink，`*p = 7` 第一笔写入访问的就是没映射进本进程的页（内核的 si_code 记为 MAPERR），当场 SIGSEGV。

替死鬼案的"替"体现在：sink 全程无辜，却因为调用方递来脏指针而背上 #0 帧。生产里大量"崩在工具函数"的案子都是这个结构——回指 frame 1~3 的脏值，通常几步就到真凶。

## Pitfalls & Q&A

- **现象：`stack smashing detected` 但 bt 里全是 `??` 或 abort 链，看不到业务帧**。保护器在函数**出口**才核对，此时栈帧已展开，业务上下文部分丢失。
  解法：core 里向上翻帧找调用方局部变量的脏值回指；或 ASan 构建（`-fsanitize=address`）在写入当场拦截并直接打印案发行。
- **现象：同样的越界代码，有的机器崩、有的不崩**。arr[4] 踩谁取决于栈帧布局（变量排布、对齐、保护器开关），布局随编译器版本/标志变化。解法：不赌布局，用签名值+core 回指做确定性分析；本实验的 `-fno-stack-protector` 仅用于教学复现，生产代码永远保留保护器。
- **现象：info locals 里数组显示成一串大数，看不出是签名**。gdb 默认按十进制打印。解法：`print/x arr` 按十六进制看，0x5a 重复模式立刻显形——签名值要选"十进制里不显眼、十六进制里扎眼"的模式。

**Q1：off-by-one 为什么总写成 `i <= n`？** 意图是"处理到第 n 个"，但数组下标从 0 起，第 n 个的下标是 n-1，`<=` 多走了 arr[n] 这一步。C 族语言没有数组边界检查，这一步直接落进邻居槽位；这也是 Python 式 `range(n)` 语义被羡慕的原因。

**Q2：`guard = 40` 是巧合吗？** 是设计：循环写 `arr[i] = i * 10`，i=4 落笔值恰为 40。生产现场的脏值不会自带答案，但排查动作相同——把脏值与"近期所有写操作的特征值"比对（常量、公式、指针形态）。脏值分析的价值在可回指性，不在巧合。

**Q3：保护器既然能拦，为什么不只交保护器案？** 保护器只覆盖"栈帧内数组贴近哨兵"的布局，堆越界、越界读、远距离踩踏都不拦；且它只知道"被踩了"，不知道"被谁踩"。三案并排的意义：看清防线的行为边界，才能在它缺席（堆案）或失效（布局偏离）时继续用裸奔方法论断案。

**Q4：栈帧里变量排布是编译器定的，怎么让 p 一定挨着 arr[4]？** 不一定挨着——这正是布局依赖的脆弱性。本实验实测 aarch64（64 位 ARM 架构）gcc -O0（不做优化的编译档位）下两者相邻（同址证据已打印）；换成其他编译器/优化级别，arr[4] 可能踩到别的邻居。

教学上刻意选了可复现的布局；工程上从"踩了 A 还是 B"的赌局升级为"签名值+core 回指"的确定性方法，才是本实验要留下的能力。
