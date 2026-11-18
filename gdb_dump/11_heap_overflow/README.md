# 11 · 堆溢出破坏元数据：崩溃点在千里之外

> 堆越界是所有内存错误里最"延迟引爆"的一类：越界写本身无声无息，崩在之后某个毫不相干的 malloc/free 里——崩溃点与案发行隔着一个函数、一段堆区、甚至一次复用。本实验用"相邻堆块 + 越界踩元数据"构造确定性引爆：memset 多写 16 字节砸烂邻居的 chunk 头，free(b) 时 glibc 报 `double free or corruption (out)` 并 SIGABRT。core 的 bt 定位崩溃点，valgrind 当场指认案发行——两层结论互证定责。开场还有个免费教学坑：malloc(16) 实际可用 24 字节，初版实验就是这么静默失败的。

## Background

项目 7 的栈越界至少"踩的是邻居变量"，崩溃点离案发行近；堆越界更远——踩的是 glibc 的记账字段（chunk 头），而记账字段只在**下一次** malloc/free 碰到它时才被检查。于是灾难的时差从几条指令拉长到任意久。

没有两层结论意识时，`corruption` 类崩溃几乎没法修：bt 指向 free（一个谁都没改过的函数），改它毫无意义；真凶的写操作在更早的时刻早已正常返回。

破局靠两件工具分工：core 的 bt 负责"崩在哪"（glibc 检测链 + 崩溃行），valgrind/ASan 负责"谁写的"（越界写发生当场拦截并给出案发行）。本实验把两条证据链都拿到手，再互相印证。

## What

glibc 的每个堆块（chunk）前有一段记账头：prev_size 与 size 两个 8 字节字段记录块的尺寸与邻居信息，malloc/free 全靠它们在堆里导航。

prev_size 槽位平时归上一块的可用区复用，所以日常按"8 字节头 + 24 字节可用"记账（详见 Pitfalls Q2）。

越界写一旦越过**可用区**，第一个砸的就是邻居的 chunk 头——记账一坏，之后任何触碰这个块的 malloc/free 都会触发 glibc 的完整性检测并 abort。

两个容易翻车的细节：

- **可用区陷阱**：glibc 最小 chunk 是 32 字节 = 8 字节头 + 24 字节可用。malloc(16) 实际可用 24 字节——"请求 16 写 24"不越界！本实验初版就静默失败在这里，最后写 40 字节才引爆。
- **签名自带指纹**：本实验用 'A'（0x41）填充，被踩坏的 size 字段全变成 0x41——core 的 bt 参数栏直接把它亮出来（十进制 4702111234474983744，十六进制 0x…40：glibc 读 size 时按惯例清掉最低 3 个标志位，内存里写的仍是 8 个 0x41），被踩字段自带签名。

可以把 chunk 头想成每节车厢之间的连接器：往邻居家堆块"多塞几件行李"，塞坏的不是他的行李，是两节车厢之间的挂钩——列车（堆）照常开，直到下一次挂钩检查（free）才脱轨。但和列车不同的是，挂钩上留着脚印：踩坏的字段全是你的填充字节。

三步断案的证据流：

![堆溢出断案：案发行 memset → 元数据被签名覆盖 → free(b) 引爆 → core 与 valgrind 两层结论互证](images/heap_overflow.svg)

上图怎么读：主路径是案件的时间线——memset 越界写（案发行）→ b 的 chunk 头 size 字段变成 0x4141…41 → free(b) 触发 glibc 检测（崩溃点）→ SIGABRT core。

分支证据是 valgrind 的当场拦截（Invalid write 直接指认案发行），与 core 在"两层结论"汇合。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/11_heap_overflow/images/heap_overflow.html)
> （或本地打开 [`images/heap_overflow.html`](images/heap_overflow.html)）。

## When to Use

三件事发生时，本案的两层结论法直接用：

- 崩溃在 free/malloc/realloc 内部且消息带 corruption/invalid size——崩溃点是 glibc 的检测器，不是凶手
- 崩溃点所在的堆操作"代码从未改过"——元数据被更早的越界写踩了，回溯时间轴
- 复现环境在手——valgrind/ASan 先跑一遍拿案发行，再对 core 验证崩溃点，两层闭环

什么时候不需要：越界发生在栈上（项目 7 的结构，两层离得近）；ASan 构建里越界当场就拦（无需两层结论，报告即答案）。

| 证据 | 指认 | 角色 |
|:---|:---|:---|
| bt 的 abort 链 + 业务行 | 崩溃点（free(b) 所在行） | core 的职责 |
| valgrind Invalid write + 案发行 | 案发现场（memset 所在行） | 交叉印证 |
| bt 参数栏的被踩字段值 | 被踩字段自带签名 | 意外的指纹 |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器。

**第一步：越界写 → 引爆**（`./run.sh crash`）：

```text
=====> [crash] 越界写 → 自述打印 → free(b) 引爆（SIGABRT 134）
  ✅ ovf：exit 134，core 落盘
  ✅ stderr 横幅：corruption (out)
  ---- 程序自述与 glibc 消息（stderr 原文） ----
  │ A: a=0xaaaaebd9e2a0 b=0xaaaaebd9e2c0（相邻堆块）
  │ B: 越界前 b 前 8 字节 = bbbb
  │ C: 越界写完成（40 字节 'A'，越过 a 的可用区 16 字节）
  │ D: b 前 8 字节 = AAAAAAAA（数据区可能还活着）
  │ E: free(a) 成功——灾难引信已埋下
  │ double free or corruption (out)
  ...（bash 另打印一行 Aborted (core dumped) 播报，略）...
```

诚实预期：D 行已经能看到越界的痕迹——b 的数据区被 'A' 渗进来（说明写穿的不止元数据）；真正的引爆延迟到 E 之后的 free(b)。a 与 b 的地址相差 0x20（32 字节，一个最小 chunk），验证"相邻堆块"。

**第二步：core 断案 + valgrind 交叉印证**（`./run.sh analyze`）：

```text
=====> [analyze] 两层结论：崩溃点在 free(b)，案发行在 memset
  │ ...（[New LWP] 初始化、#0 pthread_kill / #1 pthread_kill_internal / #2 raise 投递帧与 gdb 缺 libc 源码的 warning 略；同一 #0 由启动信息与 bt 各打一次）...
#5  0x0000ffff8cb31fdc in malloc_printerr (str=… "double free or corruption (out)") at ./malloc/malloc.c:5775
#6  _int_free_merge_chunk (av=…, p=p@entry=0xaaaaebd9e2b0, size=4702111234474983744) …
  ✅ 崩溃链闭合：heap_overflow.c:26（free(b) 检测到元数据损坏）→ malloc_printerr → abort
  ⚠️  案发行不在 bt 里——memset 在 main 里正常返回了；两层结论要靠程序自述 C/D 与 valgrind

=====> [valgrind] 交叉印证：valgrind 在越界写发生当场拦截（定位案发行）
  │ ==47== Invalid write of size 8
  │ ==47==  Address 0x…050 is 0 bytes after a block of size 16 alloc'd
  │ ==47== Invalid write of size 8
  ✅ valgrind 指认案发行：heap_overflow.c:19（memset 越界写）—— 与崩溃行形成两层结论
```

诚实预期：bt 的地址与 size 数值随运行变化，但 `size=4702111234474983744`（= 0x…40，内存里写的 8 字节全是 0x41，glibc 读取时清掉 3 个标志位）这个"签名值"稳定——它就是 memset 填的 'A'。

valgrind 的"0 bytes after a block of size 16"表述稳定。glibc 消息的措辞随踩坏的元数据种类变化，只要含 corruption/invalid 即定性成功；`==NN==` 是 valgrind 进程号，每次运行不同；bt 顶部的投递帧与 warning 与分析无关。

## How It Works

### 手动断案全流程：被踩字段自带签名

对 ovf 的 core 手动走一遍（transcript 逐字来自真实会话；地址与数值随运行不同）。容器里执行 `gdb -q build/heap_overflow cores/ovf/core`：

**bt 10 通读检测链，#6 的参数就是指纹**：

```text
#5  0x0000ffff8cb31fdc in malloc_printerr (
    str=str@entry=0xffff8cbfffc0 "double free or corruption (out)") at ./malloc/malloc.c:5775
#6  0x0000ffff8cb340ec in _int_free_merge_chunk (
    av=0xffff8cc50a50 <main_arena>, p=p@entry=0xaaaaebd9e2b0, 
    size=4702111234474983744) at ./malloc/malloc.c:4676
(gdb)
```

#6 的 size 参数 = 4702111234474983744——十六进制 0x4141414141414140：内存里 8 个字节全是 0x41（完整值 0x4141414141414141），glibc 读 size 时清掉最低 3 个标志位，所以尾数是 0 不是 1。**glibc 读到的"块大小"就是凶手写下的字节**，被踩字段自带签名，这是堆破坏案的常见指纹。

**`frame 6` + `info args` 确认**：

```text
(gdb) frame 6
  ...（gdb 加载 core 的头部提示行略；frame 6 后 gdb 打印的 malloc.c 源码缺失 warning，略）...
#6  0x0000ffff8cb340ec in _int_free_merge_chunk (
    av=0xffff8cc50a50 <main_arena>, p=p@entry=0xaaaaebd9e2b0, 
    size=4702111234474983744) at ./malloc/malloc.c:4676
(gdb) info args
av = 0xffff8cc50a50 <main_arena>
p = 0xaaaaebd9e2b0
size = 4702111234474983744
(gdb)
```

p = 0xaaaaebd9e2b0——比程序自述的 a（…2a0）大 0x10：p 指向 b 的 chunk 头，紧贴在 a 的 chunk 之后（头的 prev_size 槽位落在 a 的可用区里，size 字段才是可用区之外的第一站）。

崩溃点定性：free(b) 走到 glibc 内部，读到 size 全是 0x41，判定 chunk 损坏，走 malloc_printerr → abort。

**案发行靠 valgrind 补全**（core 里没有它——memset 早已正常返回）：

```text
==33== Invalid write of size 8
==33==  Address 0x4a7e050 is 0 bytes after a block of size 16 alloc'd
```

"0 bytes after a block of size 16"——越界写的位置紧贴 a 的合法边界之外，分配栈回溯直指 heap_overflow.c:19 的 memset。

两层结论至此闭合：崩溃点 heap_overflow.c:26（free(b)），案发现场 heap_overflow.c:19（memset）；修复落在案发行（长度边界），动崩溃行毫无意义。

### 可用区陷阱：初版实验为什么静默失败

本实验的第一版 memset 只写 24 字节——结果程序**正常跑完**。

原因：glibc 最小 chunk 32 字节（8 字节头 + 24 字节可用），malloc(16) 返回的可用区其实有 24 字节，写 24 字节没有越出可用区半步。

这个陷阱是堆实验的通用教材：判断"越没越界"要用可用区大小（malloc_usable_size 可查），不是请求大小。本案最终写 40 字节（可用区 24 + 邻居头 16），把邻居的 prev_size 与 size 两个字段全染成 0x41。

### 为什么 bt 里看不到案发行

越界写本身不产生任何异常：memset 是合法函数、写的地址当时都可写、写完正常返回。异常条件（坏元数据）要等 free(b) 读它时才成立。

这就是堆破坏案的结构性时差——**案发（写）与崩溃（读）分离**，间隔内程序可以跑任意远。生产上的对应手段正是这一对：监测器（ASan/valgrind）抓写点，core 分析定炸点，时间轴回溯合并定责。

## Pitfalls & Q&A

- **现象：按请求大小多写几字节"测试越界"，程序毫无反应**。可用区陷阱：请求 16 实得可用 24（最小 chunk），写 24 字节在合法范围内。解法：实验与审计都用 malloc_usable_size(3) 查实际可用区；真实事故的越界距离往往更大，不要被小实验的"没崩"麻痹。
- **现象：glibc 消息是 `malloc(): invalid size` 或 `free(): invalid next size`**。同为元数据检测，检测点不同（malloc 侧检查新分配块、free 侧检查被释放块与邻居）。解法：手法一致——abort 链定崩溃点 + valgrind 定案发行，消息文本只影响措辞。
- **现象：valgrind 报的地址与 core 里的堆地址完全不同**。valgrind 使用自己的分配器（地址空间重排）。解法：对账靠"块尺寸 + 偏移 + 调用栈"，不靠裸地址；两份报告的堆块叙事一致即可互相印证。

**Q1：为什么被踩的 size 恰好是完整的 0x4141414141414141？** memset 用同一字节填充 40 字节，落在 size 字段的 8 字节全部是 0x41。

真实事故里脏值往往是"半新半旧"，但只要字段被踩，glibc 读出的就是凶手写的字节——这也是"用特征字节填充缓冲区"（如 0x41、0x5a）成为测试惯例的原因。

**Q2：先 free(a) 为什么没崩？** a 自己的 chunk 头完好（越界是向**高地址**写的），free(a) 检查 a 的元数据通过；坏的是 b 的头（在 a 的高地址侧）。爆炸顺序取决于哪个块的元数据被踩、哪个块先被触碰——这也是堆案时差难以预测的根源。

**Q3：能不能只在 core 里定位案发行、不用 valgrind？** 能但更费劲：把被踩字段当签名，在源码/二进制里搜"谁会写这种值"（本例 0x41 模式），再对时间轴——本案程序自述的 C/D 打印已经暴露了数据被渗，真实现场则常需审计嫌疑写点。valgrind/ASan 把这步压缩成一行报告，能用则用。

**Q4：为什么消息说 double free？本案只 free 了一次 b。** glibc 的检测消息按"最可能的病因"命名——b 的 chunk 头被踩后，prev_size/size 的组合让 glibc 把它误判为"已在释放状态的块"。消息是启发式的，断案要靠 size 参数栏的实证值，不能只读措辞。
