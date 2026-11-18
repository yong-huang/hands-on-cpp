# 09 · use-after-free：tcache 静默污染与"被新主人夺舍"

> use-after-free（UAF，释放后使用）最阴险的地方是**时崩时不崩**。
>
> 本实验用一个程序走完 UAF 的完整四时序：A 分配初始化 → B free（小块进 tcache——glibc 的线程级空闲块缓存，前 16 字节被元数据（缓存自己的记账字段）覆盖——静默）→ C 同尺寸 malloc（LIFO——后进先出，最后释放的块最先被发回——拿回同一块——复用）。
>
> D 新主人覆写函数指针槽位（0x5a5a… 签名——程序特意写入、便于事后认领的标记值——夺舍）→ E 旧指针调用——SIGSEGV（段错误，访问无权限内存的信号）。
>
> core（core dump，进程崩溃时操作系统转储的内存现场文件）定格 E 现场，程序自拍的 A-D 内存快照与 valgrind 的当场拦截三方互证。

## Background

悬垂指针（项目 5）读一个已释放的大块会崩，因为页被 munmap 了。但生产里多数 UAF 不是这样：小块 free 后页还映射着，读它、写它都不崩——只是数据悄悄被换成了别人的。

这种静默污染的排查成本极高：程序带着被污染的数据跑了几百毫秒才在无关的地方崩掉。

崩溃点与案发现场隔着一次复用、两层调用，printf 调试几乎无从下手。

两条路破局：一是理解 glibc 的复用规律（tcache，线程缓存释放块的链表），把"谁会拿到这块、什么时候覆写"变成可推演的时序。

二是用 valgrind/ASan（AddressSanitizer，编译时加 -fsanitize=address 的内存错误检测器）这类工具在错误发生**当场**拦截——它们给每个分配记账，free 之后任何访问都逃不掉。本实验两条都走。

## What

tcache（thread caching malloc，glibc 的线程级释放块缓存）是理解本案的关键机制。

free 一个小块时，glibc 不还页，而是把块挂到本线程的空闲链表头部——顺便把块的前 16 字节改写成链表元数据（next 指针 + key 标识）。同尺寸的下一次 malloc 按 LIFO 直接拿回这块。

于是 UAF 的演化链是确定的：

| 时序 | 堆块状态 | 旧指针读到的 | 崩吗 |
|:---|:---|:---|:---|
| A 分配 | alice / 1001 / logout | 自己的数据 | 否 |
| B free | 前 16B 变 tcache 元数据 | "alice" 没了，id 还在 | 否（静默） |
| C 复用 | 同一块给了新主人 v | v 写什么它是什么 | 否（静默） |
| D 覆写 | logout 槽位 = 0x5a5a… 签名 | 函数指针变成签名值 | 否（静默） |
| E 调用 | —— | —— | **SIGSEGV** |

可以把 tcache 复用想成酒店退房：房间立即挂上"待清洁"（元数据覆盖），下一位同房型客人（同尺寸 malloc）直接入住。

旧房客的房卡（旧指针）却还有效。但和酒店不同的是，没人给你换锁：旧指针看到的是新住客的行李（D 时序的覆写）。

用旧房卡开保险柜（E 时序的调用）就是本案的 SIGSEGV。

一块堆内存的一生与三方证据：

![堆块一生：A 分配、B 静默、C 复用、D 夺舍、E 崩溃，x/16gx 与 valgrind 交叉印证](images/uaf.svg)

上图怎么读：主路径是堆块的五个时序状态（A→B→C→D→E），下方是两条证据线——x/16gx 在 B 时序对堆块拍快照（alice → 元数据 → 5a5a 的内容变化），valgrind 在错误发生当场拦截（不等 E 的崩溃）。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/09_use_after_free/images/uaf.html)
> （或本地打开 [`images/uaf.html`](images/uaf.html)）。

## When to Use

两件事发生时，本案的时序分析法直接上：

- 崩溃 pc（program counter，程序计数器——CPU 下一条要执行的指令地址）是一个"看着眼熟"的垃圾值——签名值回指可能就是某次复用写进去的数据
- UAF 疑案"复现不稳定"——用四时序框架定位当前处在哪一环（污染了？复用了？夺舍了？）
- 评估要不要上 ASan——本案 valgrind 对照就是答案的预演

什么时候不需要：读到 free 元数据但没造成任何后果（静默污染无下游解引用）——那是定时炸弹不是案子，修复优先级照旧要排。

| 场景 | 工具 | 理由 |
|:---|:---|:---|
| 已有 core 的 E 现场 | gdb + 时序推演 | 本案主路 |
| 复现环境在手 | valgrind / ASan | 当场拦截，直接给出分配/释放栈 |
| 疑似但无复现 | 签名值审计（0x5a 等模式） | 从垃圾值反查写入者 |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器。

编译阶段 gcc 会先打印多条 `-Wuse-after-free` 警告（这份代码故意制造 UAF，警告属预期），随后才进入 [crash] 步骤。

**第一步：四时序真实运行，E 时序崩溃**（`./run.sh crash`）：

```text
A 分配并初始化: user=alice uid=1001 logout=0xaaaab78e0918
B free 后前8字节: 0x0000000aaaaf5ac6（tcache next 元数据，'alice' 已没了）
C 同尺寸再分配: 拿回同一块（tcache 复用）（v=0xaaaaf5ac62a0 s=0xaaaaf5ac62a0）
D 新主人覆写后 s->logout = 0x5a5a5a5a5a5a5a58（签名值）
  ...（bash 播报一行 Segmentation fault (core dumped)——行号与 PID 每次运行不同，略）...
  ✅ uaf：exit 139（调用被夺舍的函数指针），core 落盘
```

诚实预期：A-D 四行自述是程序自己打印的内存快照（setvbuf 无缓冲，崩溃前全部落袋）。

"B 后前 8 字节"的值每次运行不同（tcache next 是堆地址，带随机化），但"alice 消失、变成堆地址"的模式稳定。C 行的 `v == s` 判断保证复用成立——若某环境显示"拿到别的块"，说明该环境 glibc 配置不同，时序后续照旧但需人工对块。

**第二步：E 现场断案与 valgrind 交叉印证**（`./run.sh analyze`）：

```text
=====> [analyzeE] E 现场：bt #0 = 0x5a5a… 无名帧 —— 跳进新主人的签名值
  │ ...（gdb 加载 core 的线程调试头 4 行，略）...
  │ #0  0x005a5a5a5a5a5a58 in ?? ()
  │ #0  0x005a5a5a5a5a5a58 in ?? ()
  │ #1  0x0000aaaae9df0a88 in main () at uaf_reuse.c:37
  │ #1  0x0000aaaae9df0a88 in main () at uaf_reuse.c:37
  │ 37	    s->logout();            /* ← UAF 崩溃：跳进 0x5a5a… 未映射地址 */
  │ No arguments.
  ✅ E 现场：崩溃 pc = 0x5a5a…（D 步新主人写入的签名）—— UAF 链路闭合
  ...（[xview] 小节屏显 frame 1 的 s = / v = / w = 三行同址及 ⚠️ 说明；[verdict] 小节为四时序结论——见下方正文与 logs/verdict.txt，略）...

=====> [valgrind] 交叉印证：valgrind 在 UAF 读写发生当场拦截（无需等崩溃）
  │ ---- valgrind 报告关键行（全文见 logs/valgrind.txt；行首 ==NN== 为进程号，每次运行不同）----
  │ ==NN== Invalid read of size 8
  │ ==NN== Invalid read of size 8
  │ ==NN== Invalid read of size 8
  │ ==NN==  Address 0x4a7e040 is 0 bytes inside a block of size 32 free'd
  │ ==NN==  Address 0x4a7e058 is 24 bytes inside a block of size 32 free'd
  ...（另有 Memcheck 横幅与 total heap usage 两行，略）...
  ✅ valgrind 印证：3 处 Invalid read 全部指到已 free 的堆块（与 core 定位互证）
```

诚实预期：bt #0 的签名地址稳定（程序自己写的 0x5a5a…58）；`frame 1` 的三个指针（s/v/w）同址是 tcache 复用的实锤。

valgrind 报的 3 处错误全是读：偏移 0 对应 B 时序读 tcache next，偏移 24 出现两次对应读 logout 槽位（D 时序打印一次、E 时序调用一次）——它与 core 的分工：core 记录 E 的死亡，valgrind 指认 B/D/E 的全部越界访问。

注意 valgrind 那一遍的行为与裸跑不同：它自带分配器，C 行显示"拿到别的块"、覆写落在另一块合法内存上，因此程序不崩、正常跑完——正好是诚实预期里"复用判断因环境而异"的实例。

## How It Works

### 手动断案全流程：三指针同址的复用实锤

对 uaf 的 core 手动走一遍（transcript 逐字来自真实会话；堆地址每次运行不同）。容器里执行 `gdb -q build/uaf_reuse cores/uaf/core`：

bt（backtrace，回溯——调试器打印的函数调用链，每行一层，#0 是崩溃时正在执行的最顶层）；frame 1 切到调用链第 1 层（这里即 main），info locals 打印该层的局部变量。

**bt 先看死亡现场**（加载 core 时 gdb 先打印一次 #0 摘要，bt 再打印一遍，两行相同属正常）：

```text
Program terminated with signal SIGSEGV, Segmentation fault.
#0  0x005a5a5a5a5a5a58 in ?? ()
#0  0x005a5a5a5a5a5a58 in ?? ()
#1  0x0000aaaae9df0a88 in main () at uaf_reuse.c:37
(gdb)
```
（bt 对 #1 不再显示源码行；37 行源码要等下一步 frame 1 才出现。）

#0 是 `?? ()` 且地址就是程序自己打印过的签名值——这不是野指针踩内存，是**通过被污染的函数指针跳转**。签名直指 D 时序的覆写者：新主人。

**`frame 1` 翻回 main，`info locals` 看三个指针**：

```text
(gdb) frame 1
#1  0x0000aaaae9df0a88 in main () at uaf_reuse.c:37
37	    s->logout();            /* ← UAF 崩溃：跳进 0x5a5a… 未映射地址 */
(gdb) info locals
s = 0xaaaaf5ac62a0
v = 0xaaaaf5ac62a0
w = 0xaaaaf5ac62a0
(gdb)
```

s、v、w 三个指针**同一个值**——旧指针、复用者、写签名的人全部指着同一块内存。

这一行就是 tcache 复用的实锤：free 之后同尺寸 malloc 把原块原样发回，三个"角色"在地址层面重叠。

UAF 案的核心证据通常就是这类"多指针同址"。

**`print s->logout` 看槽位现状**：

```text
(gdb) print s->logout
$1 = (void (*)(void)) 0x5a5a5a5a5a5a5a58
(gdb)
```

gdb 按类型把这块内存当作 `struct session` 解释：logout 函数指针已是签名值。A 时序它还是 real_logout（程序打印过 0xaaaab78e0918）——**同一个槽位、两个主人、内容换了主**。

至此时序链完整：B 的静默（元数据只占前 16 字节，logout 在偏移 24 暂时幸存）给了 C/D 可乘之机，E 完成引爆。

### B 时序的细节：tcache 元数据长什么样

free 后块的前 16 字节变成两个 8 字节字段：

- next：链表指向下一个同尺寸空闲块（B 打印里那个堆地址）
- key：2.29 起用于 double-free 检测的标识，2.34 起为随机值（项目 10 的主角）

这解释了两件事：一是"alice"为什么消失（前 16 字节正是 user[16] 的位置）；二是为什么 uid=1001 在 B 时序还能读到（uid 在偏移 16，恰在元数据覆盖的前 16 字节之外）。

UAF 读到的"半旧半新"数据本身就是复用机制的指纹。

### valgrind 为什么能当场拦

valgrind 把每次 malloc/free 记进账本，所有内存访问都过它的翻译引擎（valgrind 把程序指令逐段翻译成自己的检查指令再执行，因此每一步访存都能被核对）：B 时序的读、D/E 时序对 logout 槽位的读，发生瞬间就报 Invalid read。

它附上的位置信息与本案时序一一对应：偏移 0（0 bytes inside）是 B 时序读 tcache next。

偏移 24（24 bytes inside）出现两次，是读 logout 槽位（D 时序打印一次、E 时序调用一次）。它的代价是慢 10~50 倍，所以分工是：valgrind/ASan 在测试环境抓现行，gdb+core 在生产环境验尸。

## Pitfalls & Q&A

- **现象：UAF 读到的数据"看起来还是旧值"**。free 后块内容不立刻清零，tcache 只覆盖前 16 字节；偏移更大的槽位（如本案 uid，在偏移 16）暂时保留旧数据。
  解法：不要被"还能读到"麻痹——下一次 malloc 随时把任何槽位翻新；free 后立即置 NULL（或换所有者语义）是唯一安全姿势。
- **现象：同尺寸 malloc 没拿回那块**。tcache 被更晚的同尺寸 free 占了队首（LIFO 后进先出）。解法：复用不必是"下一发就中"，时序分析看的是"谁有机会拿到"，valgrind 的 free'd 报告不受复用干扰。
- **现象：valgrind 报了一堆 Invalid 但程序没崩**。正常——B/D 时序的静默污染它全报。这些"没崩的错"比崩溃更需要修：它们是数据完整性的洞。

**Q1：为什么本案签名值选 0x…58 结尾而不顺眼的 0x…5a？** arm64 取指要求 4 字节对齐，0x…5a 的地址对齐余数是 2——跳过去 CPU 直接报 SIGBUS（总线错误，项目 8 预告过的罕见信号的真实一例），而不是本案想要的"取指缺页"SIGSEGV。

改用 0x…58（4 对齐）后症状符合预期。选签名值要顺手校验对齐。

**Q2：tcache key 是干什么的？** glibc 2.29 起在 free 块的偏移 8 写入 key（初值取 tcache 结构地址，2.34 起为随机值），再次 free 同一块时发现 key 还在就报 double free——项目 10 的检测机制预览。

它同时是 B 时序第 9~16 字节看起来"随机"的原因。

**Q3：怎么从 core 判断"这可能是 UAF"而不是野指针？** 三个线索叠加：pc 是可读模式的数据值（如重复字节签名）；frame 1~2 里存在多指针同址；堆块区间（info proc mappings / 堆地址段）内的地址。

项目 5 的归属核查先行定性，本案的时序推演跟进归因。

**Q4：ASan 和 valgrind 选哪个？** 开发期常驻选 ASan（编译期插桩——编译时往程序里插入检查代码——慢约 2 倍，信息含分配/释放双栈）。

离线深检选 valgrind（不重编译，慢 10~50 倍）。

两者对本案都会当场报 Invalid，区别在部署成本与信息形态。

CI 里跑 ASan 构建、发布前抽查 valgrind 是常见组合。
