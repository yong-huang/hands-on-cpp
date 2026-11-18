# 06 · 栈溢出：无限递归的千层坟场

> 栈溢出崩溃表面上是"又一段错误"，内部藏着一组可测量的量：递归深度、每帧开销、栈配额、崩溃点离栈前沿多远。
>
> 本实验用**同一个程序在两种栈配额下各崩一次**（默认 8MB vs `ulimit -s 1024` 的 1MB），从两份真实 core（内核在进程崩溃瞬间把内存现场存盘得到的转储文件）里数出递归深度并验证"深度比 ≈ 配额比 = 8"，再在最深帧上测量 sp 与踩雷地址的距离——栈前沿就是崩溃点，全部用真实数值对账。

## Background

递归失控的崩溃有个恼人特点：崩溃点在"最深那一帧"，堆栈被几万个同名函数帧占满，bt（backtrace，gdb 逐层列出调用栈的回溯命令）一刷屏，有用的信息反而被淹没。

没练过的人常见的反应是往回翻日志找第一层调用，或者干脆断定"栈溢出没法分析"。而栈溢出其实是所有崩溃里**定量信息最丰富**的一类：配额、深度、帧大小、前沿位置，四个量互相可以验算。

这组量也正是生产调参的依据：线程池该给每个 worker（工作线程）多大栈（`pthread_attr_setstacksize`）、递归算法要不要改成显式栈，拍板前都值得先在测试环境崩一次、量一次。

## What

栈（stack）是线程私有的后进先出内存区：每次函数调用在栈顶压入一个栈帧（frame，存放参数、局部变量、返回地址），返回时弹出。栈从高地址向低地址生长——"压栈"是让栈指针 sp 变小。

三个关键事实构成测量基础：

| 事实 | 内容 | 在 core 里对应什么 |
|:---|:---|:---|
| 配额有限 | Linux 默认 `ulimit -s` 8192KB，超了就崩 | bt 全量的帧数 = 递归深度 |
| 栈底有守护页 | 内核在栈底放一页不可访问内存当哨兵 | si_addr = 新帧要写的地址 |
| core 随栈走 | core 按页收录栈的实际用量 | 栈用多大，core 就多大 |

可以把栈溢出想象成水漫堤坝：水位（sp）一寸寸下降，堤顶（栈底守护页）是最后防线，漫过即溃。但和水灾不同的是，溃口位置可以精确测量——崩溃瞬间 sp 与 si_addr 的差不超过一个帧（本程序一帧 304 字节），那道"溃口"就是新帧本来要落脚的地方。

本实验的测量管线：两个 core 并排，各数一次深度，对照出配额与深度的比例关系：

![栈溢出双对照：两种栈配额各崩一次，深度比约 8 倍，再测栈前沿](images/stack_overflow.svg)

上图怎么读：上两条泳道是同二进制在两种配额下各自真实崩溃（core 大小 8.2M 对 1.2M）；主路径从 8MB core 出发——bt 数帧得 27580，与 1MB 的 3436 帧对照出"约 8 倍"。

再取最深帧测量 sp−si_addr 差小于一帧（304 字节，实测见过 12 与 288 两种落点），得出"崩在最深帧、新帧越守护页"的定性结论。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/06_stack_overflow/images/stack_overflow.html)
> （或本地打开 [`images/stack_overflow.html`](images/stack_overflow.html)）。

## When to Use

三件事发生时，这套测量直接上：

- 深递归崩溃，bt 刷屏看不到头尾——限深 + 数帧 + 取最深帧三步定位
- 要给线程池定栈配额——先按本实验方法实测单帧开销，再乘安全系数
- 报警日志只有 "stack smashing / segment fault"——用深度与配额的关系验证"是不是真栈溢出"

什么时候不需要：递归深度可控且有终止条件的算法递归（例如树遍历，深度 ≈ 树高），配额足够就不必兴师动众；真正要做的是把深度上界写进设计文档。

| 手段 | 差异 | 什么时候选它 |
|:---|:---|:---|
| ulimit -s 调大 | 治标：坟场挖深一点 | 深度确实必要且有限 |
| 改显式栈（循环 + 堆） | 治本：不受栈配额限制 | 递归深度不可控（数据驱动） |
| 帧瘦身（去大局部数组） | 降单帧开销 | 帧里有大数组/大对象 |
| 崩溃测量（本实验） | 先定量再决策 | 以上所有选择的依据 |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器。编译时 gcc 的递归警告是教材：

```text
recurse_deep.c: In function 'recurse':
recurse_deep.c:5:10: warning: variable 'buf' set but not used [-Wunused-but-set-variable]
    5 |     char buf[256];              /* 每帧多吃 256 字节 */
      |          ^~~
recurse_deep.c:4:13: warning: infinite recursion detected [-Winfinite-recursion]
    4 | static void recurse(int n) {
      |             ^~~~~~~
recurse_deep.c:7:5: note: recursive call
    7 |     recurse(n + 1);             /* ← 栈耗尽时，崩溃在"最深那一帧" */
      |     ^~~~~~~~~~~~~~
```

**第一步：两种栈配额各崩一次**（`./run.sh crash`）：

```text
=====> [crash] 同一程序两种栈配额各崩一次：默认 8MB vs ulimit -s 1024（1MB）
  ✅ depth8k：默认 8MB 栈，exit 139，core 落盘（8.2M）
  ✅ depth1k：1MB 栈，exit 139，core 落盘（1.2M）
  ⚠️  两份 core 大小 8.2M 对 1.2M —— 扣除固定开销后栈部分正好 8 倍差：栈用多大，core 就多大
```

**第二步：深度对照与栈前沿测量**（`./run.sh analyze`）：

```text
=====> [analyze] 深度对照：同一程序，栈配额 8 倍差 ⇒ 递归深度 8 倍差
  │ 栈配额 8192KB → 递归深度 27580 帧
  │ 栈配额 1024KB → 递归深度 3436 帧
  │ 倍数关系      → 约 8 倍（配额比 8 倍）
  ✅ 深度对照成立：栈配额决定坟场深度

=====> [nearbottom] sp 距踩雷点测量：新帧试图越过的距离不足一帧
  ✅ sp=0xffffd0a77ed0，si_addr=0xffffd0a77ff0，两者仅差 288 字节 —— 栈前沿就是崩溃点
  ⚠️  si_addr 是新帧要写的槽位：sp 已完成下移，第一次落笔才发现越界（si_code=SEGV_MAPERR，未映射地址）
  ⚠️  崩在'最深那帧'的原因：新帧越过栈底守护页，内核当场发 SIGSEGV
```

诚实预期：深度数值（27580 / 3436）与 si_addr、sp 每次运行都会变——递归深度取决于当次栈的真实用量，地址带随机化；**"约 8 倍"的比例、"sp 与 si_addr 的差小于一帧（304 字节）"、"#0 参数读不出"这三个结论稳定可复现**。

差值实测见过 12 字节（崩在存 n 的槽位）与 288 字节（崩在保存 x29/x30 寄存器对的槽位）两种落点，都在新帧之内。

照敲时 bash 会打印两行 `Segmentation fault (core dumped)`——这是两个现场真实崩溃的标志。数帧用的是全量 bt（2.7 万帧），gdb（GNU 调试器）要跑几秒，属正常。

单独跑 `./run.sh analyze` 或手动 gdb 时会多出 `warning: exec file is newer than core file`——重新编译过、二进制比 core 新而已，源码未变即无害。

## How It Works

### 手动断案全流程：在最深帧上做测量

对 depth8k 的 core 手动走一遍（transcript 逐字来自真实会话；n 与地址每次运行不同）。先进交互容器（退出用 exit）：

```bash
docker run --rm -it -v "$PWD":/work -w /work gdb-lab:ubuntu24 bash
```

容器里执行 `gdb -q build/recurse_deep cores/depth8k/core`：

**`bt 5` 限深看头**——注意 gdb 主动告诉你后面还有：

```text
(gdb) bt 5
#0  0x0000aaaae552081c in recurse (
    n=<error reading variable: Cannot access memory at address 0xffffd0a77edc>)
    at recurse_deep.c:4
4	static void recurse(int n) {
#1  0x0000aaaae5520854 in recurse (n=27576) at recurse_deep.c:7
#2  0x0000aaaae5520854 in recurse (n=27575) at recurse_deep.c:7
#3  0x0000aaaae5520854 in recurse (n=27574) at recurse_deep.c:7
#4  0x0000aaaae5520854 in recurse (n=27573) at recurse_deep.c:7
(More stack frames follow...)
(gdb)
```

头两条信息直接可见：全是 recurse 同名帧（递归实锤）；#0 的参数 `n` 读不出（其槽位已落在守护页之外，gdb 无法访问）。

`(More stack frames follow...)` 提示深度远不止 5——全量数帧才有意义，但日常断案 `bt 5` 的头几层足够看清形态。

**`frame 1` 退一层，读出深度计**：

```text
(gdb) frame 1
#1  0x0000aaaae5520854 in recurse (n=27576) at recurse_deep.c:7
7	    recurse(n + 1);             /* ← 栈耗尽时，崩溃在"最深那一帧" */
(gdb) info args
n = 27576
(gdb)
```

崩溃帧自己坏了就退一层看（项目 3 的手法在深栈场景的正式应用）：#1 的 n = 27576 完好——它是崩溃瞬间的递归深度。这个数每次运行都不同（27.5k~27.6k 区间），但量级稳定。

**回到 #0，测栈前沿**：

```text
(gdb) frame 0
#0  0x0000aaaae552081c in recurse (
    n=<error reading variable: Cannot access memory at address 0xffffd0a77edc>)
    at recurse_deep.c:4
(gdb) info registers sp
sp             0xffffd0a77ed0      0xffffd0a77ed0
(gdb) p $_siginfo._sifields._sigfault.si_addr
$1 = (void *) 0xffffd0a77ff0
(gdb)
```

sp = 0xffffd0a77ed0，si_addr = 0xffffd0a77ff0：**两者只差 288 字节（小于一帧 304 字节）**。

`disassemble recurse` 看 recurse 的 prologue（函数开场白——进入函数后先腾出本帧空间的那几条指令）：

```text
(gdb) disassemble recurse
Dump of assembler code for function recurse:
   0x0000aaaae5520818 <+0>:	sub	sp, sp, #0x130
=> 0x0000aaaae552081c <+4>:	stp	x29, x30, [sp, #288]
   0x0000aaaae5520820 <+8>:	add	x29, sp, #0x120
   0x0000aaaae5520824 <+12>:	str	w0, [sp, #12]
   ...（中间 10 条指令：canary 读初值与 buf[0] 写入等准备动作，与本断案无关，略）...
   0x0000aaaae5520850 <+56>:	bl	0x0000aaaae5520818 <recurse>
   ...（后面还有取返回地址与 ret，略）...
End of assembler dump.
(gdb)
```

`sub sp, sp, #0x130`：先把 sp 下压 0x130（304）字节——正是每帧大小。

`=>` 标记的就是崩溃瞬间那条指令：`stp x29, x30, [sp, #288]` 把 x29/x30 寄存器对存进 sp+288 槽位，而 si_addr（0xffffd0a77ff0）= sp+288——严丝合缝。

另一种常见落点是 `+12` 的 `str w0, [sp, #12]`（存 n 的槽位，差 12 字节）。

守护页相对新帧顶的落点位置随启动环境变化，两种形态都见过。

无论落在哪：递归调用的 `recurse(n + 1)` 已把 sp 压到新帧最低点，第一次落笔就踩进守护页——内核当场报 SEGV_MAPERR（未映射地址）。崩溃点不是"栈的中间某处"，就是栈前沿本身。

### 深度怎么数，倍率怎么算

数帧没有玄学：全量 bt 的输出每行以 `#` 开头，`gdb -batch -ex 'set pagination off' -ex bt ... | grep -c '^#'` 即深度（脚本里的 depth_of）。两份 core 的数对照：

```text
栈配额 8192KB → 递归深度 27580 帧
栈配额 1024KB → 递归深度 3436 帧
```

倍率的来源：每帧大小固定（本程序 ≈ 8MB ÷ 27580 ≈ 304 字节，含 buf[256]、对齐与保存的寄存器），配额除以帧大小就是深度。

所以"深度比 ≈ 配额比"不是巧合而是必然——反过来用更妙：**拿一次崩溃的深度反推单帧开销**，给线程栈配额定参数。

### 崩溃为什么总在"最深那帧"

栈溢出的死法是"新帧越界"，而新帧永远发生在最深一层——递归第 27581 次调用把 sp 压到配额边界以下，第一笔写入就撞守护页。

之前的 27580 帧全部安然无恙，所以 core 里 #0 之后的每一帧都是"健康的历史"，只有 #0 携带越界证据。这也是深栈断案的两段式读法：形态看 #0~#5，数据看 frame 1 附近，越界证据看 sp 与 si_addr 的差。

## Pitfalls & Q&A

- **现象：调大 `ulimit -s` 后崩溃依旧，只是更晚**。栈配额是"坑有多深"，不是"坑有没有"——无限递归配多少都填满。解法：先修递归终止条件或改显式栈，配额只是缓冲垫。
- **现象：worker 线程的栈溢出深度和主线程差很多**。线程栈大小不继承 ulimit -s 时由 pthread 属性决定（glibc——C 运行时库——默认通常也是 8MB，但容器/嵌入式环境常见被调小）。解法：对线程案先 `info threads` 选到崩溃线程再测深度，配额按线程各自的创建参数查。
- **现象：`bt` 全量在几万帧时非常慢甚至卡住**。帧数越大 gdb 回溯开销越大。解法：永远先 `bt N` 看形态，需要精确深度才数全量；分页务必关掉（`set pagination off`），否则 batch 模式会挂起。

**Q1：为什么深度是 27580 这种"不整"的数？** 深度 = 配额 ÷ 单帧大小，除不尽加上对齐余量，落在几千分之一的误差内很正常。两次运行差几十帧（27576/27584/27590 都实测过），来自环境变量、栈起始对齐等启动期差异——量级稳定即可，别纠结个位。

**Q2：buf[256] 那一行删掉，深度会变吗？** 会，而且变化明显：单帧从 ~304 字节缩到 ~48 字节，同样 8MB 能容纳约 17 万帧。这正是"帧瘦身"调参的实测方法——改完崩一次，深度立刻告诉你省了多少。

**Q3：怎么判断一个崩溃"是不是"栈溢出？** 三个指纹一起看：bt 全是同名递归帧（或调用链极深）；#0 参数读不出（落在守护页外）；sp 与 si_addr 差小于一帧（本程序一帧 304 字节，实测 12 或 288 字节）。三者齐备即是；缺一则警惕"深调用链的其他死法"冒充。

**Q4：主线程和 worker 线程的栈溢出，core 里有区别吗？** 结论一样，位置不同：主线程栈由内核按 rlimit（资源限额，`ulimit -s` 设置的就是它）管理。

worker（工作）线程栈是 glibc（C 运行时库）用 mmap（向内核申请一段私有内存的映射机制）出来的私有映射。

项目 17 的多线程断案里，worker 栈溢出时要先 `info threads` 切到肇事线程，其余手法与本实验完全一致。
