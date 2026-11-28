# 18 · 信号处理函数内崩溃：〈signal handler called〉双层帧

> 信号处理函数（signal handler，内核在信号到达时打断当前执行流去调用的函数）里的崩溃有个独特指纹：bt 里会插进一行 `<signal handler called>`——内核在主栈与 handler 之间砌的过渡帧。本实验注册一个违规 handler（里面调 printf 又解引用 NULL），kill -USR1 真实触发，core 的 bt 呈现"主栈现场 → signal 帧 → handler 崩点"的三段结构，并引出 async-signal-safe 白名单纪律。

## Background

handler 里最容易犯的错是"把信号当成事件回调来写"——在里面 printf 记日志、malloc 分配、拿锁改全局结构。这些代码单看都没毛病，跑起来却在信号到达的瞬间爆炸（死锁或崩溃），而且崩点离"看起来有错的代码"隔着一层内核插入的帧。

没有双层帧意识时，bt 里的 `<signal handler called>` 像天书；有人甚至把 handler 崩点与被打断的主栈现场混为一谈，修错地方。

答案在两层结构里：信号帧（`<signal handler called>`）以上是 handler 自己的世界，以下是被打断的主栈现场。分层解读 + async-signal-safe 白名单纪律，handler 类崩溃的定性五分钟内完成。

## What

signal handler 是内核替你调用的函数：信号到达时，内核在当前线程的栈上构建一个跳板帧（bt 里显示为 `<signal handler called>`），从那里进入 handler。

handler 返回后经跳板回到被打断处继续执行——前提是 handler 没把现场搞坏。

**async-signal-safe**（异步信号安全）是 handler 的纪律红线。

handler 可能打断"任意代码"，包括正持有 stdio/malloc 内部锁的代码——在 handler 里再调 printf/malloc 就是重入，死锁或崩溃。安全白名单只有极小的集合（写 `volatile sig_atomic_t` 标志、`kill` 等）。

可以把 signal 帧想成"突然推门进来的访客在你面前垫的一张纸"：纸以下是打断前你正在做的事，纸以上是访客在你桌上做的事。但和纸不同的是，这张纸是内核垫的、位置固定——bt 里见到它，就等于宣告"以上是 handler，以下是主栈"，三段结构一目了然。

bt 的三段结构与本案崩点：

![signal handler 内崩溃：主栈现场 → signal 帧 → handler 崩点，unsafe 违规指认](images/sig_handler.svg)

上图怎么读：主栈泳道是信号前的现场（pause 挂起等信号）；handler 层在 signal 帧之上——本案 handler 先犯 printf 违规、再解引用 NULL 崩溃；断案泳道给出三段解读与白名单纪律。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/23_sig_handler/images/sig_handler.html)
> （或本地打开 [`images/sig_handler.html`](images/sig_handler.html)）。

## When to Use

三件事发生时，双层帧解读直接用：

- bt 里有 `<signal handler called>`——先分层：以上是 handler 嫌疑区，以下是主栈现场
- handler 类崩溃反复不定（有时死锁有时崩）——unsafe 调用重入的经典画像
- review 信号处理代码——白名单纪律是唯一标准

什么时候不需要：程序不注册任何 handler（信号走默认处置，无此结构）；用 sigwait 同步等信号的模型（handler 退化为普通函数调用上下文）。

| bt 形态 | 定性 | 下一步 |
|:---|:---|:---|
| `<signal handler called>` 之上崩 | handler 内部问题 | 白名单违规排查（本案） |
| handler 返回后、主栈继续时崩 | handler 破坏了现场 | 检查被改的全局/栈写越界 |
| 无 signal 帧、崩在等待原语里 | 与信号无关的并发问题 | 项目 17/19 视角 |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器（脚本内部用 kill -USR1 触发信号）。

**第一步：真实触发 handler 崩溃**（`./run.sh crash`）：

```text
=====> [crash] kill -USR1 触发 handler → handler 内解引用 NULL → 双层 signal 帧
  ✅ sig：exit 139，core 落盘（handler 内二次崩溃）
  ---- 崩溃前的自述 ----
  │ main: 已注册 handler，等待 SIGUSR1（kill -USR1 15）
  │ handler: 收到信号 10，准备写日志……
  │ handler: 再解引用 NULL（二次崩溃）
```

**第二步：bt 三段结构与白名单指认**（`./run.sh analyze`）：

```text
=====> [frames] bt 全景：〈signal handler called〉双层帧结构
  │ Program terminated with signal SIGSEGV, Segmentation fault.
  │ #0  0x0000aaaab05f094c in bad_handler (sig=10) at sig_handler.c:11
  │ #1  <signal handler called>
  │ #2  0x0000ffff9f576a10 in __libc_pause () at ../sysdeps/unix/sysv/linux/pause.c:31
  │ #3  main () at sig_handler.c:18
  ✅ 双层帧确认：主栈帧 → 〈signal handler called〉→ handler 崩点
```

诚实预期：#0 的行号（sig_handler.c:11）与 `<signal handler called>` 字样稳定；地址与 PID 每次运行不同；#1 行的尖括号是 gdb 对内核过渡帧的固定显示格式，不是符号缺失。SIGUSR1 的编号 10 对应 handler 参数 `sig=10`。

## How It Works

### 手动断案：三段结构的逐帧解读

对 sig 的 core 手动走一遍（transcript 逐字来自真实会话；地址每次运行不同）。容器里执行 `gdb -q build/sig_handler cores/sig/core`：

```text
(gdb) bt 6
#0  bad_handler (sig=10) at sig_handler.c:11
11	    *p = 1;                         /* ← 崩溃：handler 内 SIGSEGV，bt 有两层 signal 帧 */
#1  <signal handler called>
#2  __libc_pause () at ../sysdeps/unix/sysv/linux/pause.c:31
#3  main () at sig_handler.c:18
18	    pause();                        /* 挂起等信号 */
(gdb)
```

三段读法：**#0 是 handler 崩点**（sig=10 就是 SIGUSR1 的编号，参数还留在栈上）；**#1 是内核垫的过渡帧**——信号到达时 pause 正在挂起，内核构建 signal 帧把控制流引到 handler，这行就是那面"墙"。

**#2/#3 是被打断的主栈现场**——pause 挂起等信号的 main，完好保真。分层结论：问题在 handler 里，主栈只是被路过。

### 违规指认：handler 里的 printf 为什么危险

bt 里 #0 之前的 `handler: 收到信号 10，准备写日志……` 自述来自 handler 内的 printf——它已被成功执行，是"第一个危险动作"的痕迹。

printf 持有 stdio 内部锁、内部还可能 malloc：如果信号恰好打断的是另一处正在 printf/malloc 的代码，handler 里的重入会死锁（锁没人放）或破坏堆（malloc 重入）。

本案单线程，重入对象是"挂在 pause 上的 main"——没有锁冲突，所以死锁没发生，第二个危险动作（NULL 解引用）接棒引爆。

安全写法的对比：handler 只写 `volatile sig_atomic_t got_signal = 1;`（单字赋值，白名单成员）。

主循环轮询这个标志再做日志/清理——工作交回被打断的上下文，重入不可能发生。

工作交回被打断的上下文，重入不可能发生。

### 双层帧的通读原则

`<signal handler called>` 是分界线：以上三问（handler 为什么被调、里面做了什么 unsafe 动作、崩点在哪一行），以下三问（主栈当时在干什么、有没有被 handler 破坏、信号从哪发来）。两条线各查各的，混在一起读就会"看到 handler 崩点却去改 main"。

## Pitfalls & Q&A

- **现象：handler 类崩溃"有时死锁有时崩"，行为不定**。unsafe 重入的后果取决于信号打断的时机（是否在持锁/持堆的窗口内）。解法：不用赌时机——handler 里只留白名单动作，重活交回主循环。
- **现象：bt 里有两层 `<signal handler called>`**。handler 执行中又来一个信号（默认 handler 执行期间同类信号阻塞，但不同信号可嵌套）。解法：逐层读，每层按本案三段法解读；多层嵌套是 handler 耗时过长的信号。
- **现象：`info locals` 在 handler 崩点读到 sig=10 但业务变量乱码**。handler 的栈帧建在信号栈跳板上，帧变量本身可信；乱码通常来自把主栈变量误当成 handler 的。解法：先 `frame` 确认层次再取数。

**Q1：printf 在 handler 里"这次没死锁"就安全吗？** 不安全——死锁与否取决于信号打断的时机（是否撞上别的线程持锁窗口）。单线程程序撞不上锁，但 malloc 重入破坏堆的形态依旧存在，可能延迟引爆（项目 11 的结构）。

**Q2：`volatile sig_atomic_t` 为什么是白名单成员？** sig_atomic_t 保证读写不可分割，volatile 禁止编译器把它缓存在寄存器——单字赋值在 handler 与主循环之间是原子且可见的最小契约。更复杂的同步需要 sigwait 模型或信号专用的自旋保护。

**Q3：能不能在 handler 里 longjmp 出去？** 技术上可行（longjmp 本身白名单内），但被跳过的代码若在持锁/持堆状态，现场依旧被破坏——极少数合法用法之一是"从致命信号退出"的保守清理。默认建议仍是标志位模型。

**Q4：SIGUSR1 是 10 号还是 30 号信号？** 架构相关：本案 aarch64 容器实测 `sig=10`；x86_64 是 10 号USR1 值相同但编号表不同架构有差异。断案时以 `p $_siginfo.si_signo` 或 handler 参数实测为准，不背编号表。
