# 17 · 多线程崩溃定位：core 里的全员快照与真凶定位

> 多线程进程崩了，core 记录的是**全线程快照**：每个线程一份寄存器快照（NT_PRSTATUS）、各自栈页全部落盘。本实验 3 个 worker 并发干活，2 号在第 2 轮踩雷——core 里 gdb 自动停在肇事线程（`info threads` 的 `*` 标记），`thread apply all bt` 展开全员现场：真凶崩在 NULL 解引用，主线程停在 pthread_join 内部的 futex 等待，其余 worker 在 usleep——清白与肇事一目了然。

## Background

单线程的 core 断案（项目 1-16）只看一个栈；多线程服务的 core 打开是另一幅画面：gdb 默认停在"收到信号的线程"，但屏幕上还有几十个线程的现场——谁肇事、谁清白、谁只是路过，需要一套定位法。

没有方法时最常见的误判：把主线程的 bt 当成主案（它停在自己等别人结束的地方，看起来"什么都不对"），或者拿着肇事线程的栈去搜别的线程的变量。

正确的姿势是三步：`info threads` 认线程（`*` 标记 = gdb 自动停在收到信号的线程）→ `thread apply all bt` 存档全景 → 逐线程解读位置。本案再加一个定量实证：NT_PRSTATUS 的条数 = 崩溃瞬间的线程数，core 是全进程快照。

## What

多线程进程的 core 是**全进程快照**：每个线程一份寄存器快照（NT_PRSTATUS，项目 2 解剖过的进程状态区，每线程一条）+ 各线程栈页的内存映像。gdb 打开后自动选中"收到致命信号的线程"——`info threads` 里带 `*` 标记的那一个。

本案的四线程现场（真凶在 worker2，其余全部定格在等待）：

| 线程 | 崩溃瞬间的位置 | 定性 |
|:---|:---|:---|
| worker 2（LWP 18，带 `*`） | mt_crash.c:16 解引用 NULL | 真凶 |
| 主线程（LWP 16） | pthread_join 内部的 futex 等待 | 路过：等 worker 收工 |
| worker 1/3 | usleep 中 | 路过：还没干完活 |

可以把 core 想成大楼停电瞬间的全员合影：每个人都被定格在当时的姿势——肇事者举着凶器，其他人各干各的。但和合影不同的是，照片里的人还有" LWP 号"（内核线程 ID）可查，`info threads` 就是点名册。

定位流程图：

![多线程崩溃定位：SIGSEGV 定格全员快照，info threads 认真凶，thread apply all bt 出全景](images/mt_crash.svg)

上图怎么读：主路径从 worker2 的 SIGSEGV 出发——core 定格全进程（4 份 NT_PRSTATUS）→ `info threads` 认崩溃线程 → `thread apply all bt` 出全景 → 定真凶。其余两条泳道的定格位置（join 等待、usleep）是"清白证据"。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/17_mt_crash/images/mt_crash.html)
> （或本地打开 [`images/mt_crash.html`](images/mt_crash.html)）。

## When to Use

三件事发生时，三步法直接用：

- 多线程服务崩了，bt #0 停在一个"没见过的线程"里——先 `info threads` 认清它是谁
- 崩溃点在工具库深处（futex/nanosleep），怀疑"库有 bug"——先看这是不是别的线程的等待现场
- 要给团队讲清崩溃时各线程的状态——thread apply all bt 的全景就是最好的素材

什么时候不需要：单线程程序（项目 1-16 的场景）；崩溃线程数不多且 bt 直接可见案发行时，`info threads` 可以最后再看。

| 现场 | 定性 | 下一步 |
|:---|:---|:---|
| `*` 线程崩在业务行 | 真凶现场 | 沿它的 bt 查根因 |
| 其他线程停在等待原语 | 清白路过 | 无需深挖 |
| `*` 线程崩在共享数据访问 | 竞态嫌疑 | 项目 19 的死锁/竞态视角 |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器。

**第一步：3 worker 并发，2 号踩雷**（`./run.sh crash`）：

```text
=====> [crash] 3 worker 中 2 号踩雷：SIGSEGV 定格全线程快照
  ✅ mt：exit 139，core 落盘（全线程快照）
  ...（bash 一行 Segmentation fault (core dumped) 播报，略）...
  ---- 崩溃前的自述 ----
  │ worker2: 踩雷前（解引用 NULL）
  ...（另有 worker1/worker3 的 working 行，略）...
```

**第二步：三步定位**（`./run.sh analyze`）：

```text
=====> [threads] info threads：* 标记的就是肇事线程（其余线程的现场一并定格）
  │ ...（gdb 前导 4 行略，完整见 logs/threads.txt；下表 4 行为全部线程）...
  │ * 1    Thread 0xffff9335f1a0 (LWP 18) 0x0000aaaab5000a44 in worker (arg=0x2) at mt_crash.c:16
  │  2    Thread 0xffff93b6f1a0 (LWP 17) ... in __GI___clock_nanosleep …
  │  3    Thread 0xffff93b6f1a0 (LWP 16) ... in __futex_abstimed_wait_common64 …
  │  4    Thread 0xffffbce0f1a0 (LWP 19) ... in __GI___clock_nanosleep …
  ✅ threads 清单落盘：崩溃线程带 * 标记（gdb 自动停在收到信号的线程）

=====> [crashthread] 肇事线程的 bt：定位 NULL 解引用行 + 主线程的 join 等待现场
  │ #0  0x0000aaaab5000a44 in worker (arg=0x2) at mt_crash.c:16
  │ 16	            *p = 1;                      /* ← 崩溃：SIGSEGV 在这个线程 */
  │ ...（Thread 3 = 主线程停在 futex 等待，即 pthread_join 的内部原语）...
  ✅ 两线程现场齐：肇事线程崩在 :16，主线程停在 pthread_join 内部的 futex 等待

=====> [prstatus] NT_PRSTATUS 线程快照计数：core 是全进程快照的实证
  ✅ NT_PRSTATUS × 4：4 线程（3 worker + main）各一份寄存器快照
```

诚实预期：崩溃行号（mt_crash.c:16）与 `* 1` 标记稳定；LWP 号、线程地址每次运行不同；Thread 编号每次运行也可能互换——对账一律认 `(LWP n)`，不认 Thread 序号。

NT_PRSTATUS 计数依赖"2 号崩溃时其余线程都还活着"——源码里 2 号在第 2 轮就踩雷（第 16 行），worker 1/3 还在 8 轮循环的 usleep 里，快照必然收全。

若把踩雷挪到循环末尾，其余线程可能已退出、计数变小——这本身也是"快照是崩溃瞬间的"的证明。core 约 25M（各线程栈页按需收录）。

## How It Works

### 手动断案：三步法的完整会话

对 mt 的 core 手动走一遍（transcript 逐字来自真实会话；LWP 与地址每次运行不同）。容器里执行 `gdb -q build/mt_crash cores/mt/core`：

**第一步 `info threads`：点名册**：

```text
(gdb) info threads
  1    Thread 0xffff9335f1a0 (LWP 18) 0x0000aaaab5000a44 in worker (arg=0x2) at mt_crash.c:16
  2    Thread 0xffff93b6f1a0 (LWP 17) ... in __GI___clock_nanosleep ...
(gdb)
```

带 `*` 的就是 gdb 停住的线程（收到信号的线程）。每行尾部直接给出该线程的 #0 位置——点完名往往已经能指认真凶。

**第二步 `thread apply all bt 3`：全景存档**：

```text
(gdb) thread apply all bt 3
Thread 4 (LWP 19)：#0 clock_nanosleep / #1 nanosleep / #2 usleep   ← worker 干活中，清白
Thread 3 (LWP 16)：#0 futex_abstimed_wait…（pthread_join 的等待原语）← 主线程在等，清白
Thread 1 (LWP 18)：#0 worker (arg=0x2) at mt_crash.c:16            ← 真凶现场
(gdb)
```

逐线程解读：worker 1/3 停在 usleep（还没干完活）、主线程停在 futex（join 的等待原语）、worker 2 崩在自己的业务行。

**除了真凶，所有人的位置都解释得通**。反过来说：谁的 #0 位置"解释不通"（停在意外的内存操作上），谁就是下一个嫌疑人。

### NT_PRSTATUS 计数：全进程快照的实证

`readelf -nW core | grep -c NT_PRSTATUS` 数出 4 条——与崩溃瞬间的 4 个线程一一对应（项目 2 的 notes 区解剖在多线程场景的落地）。

这个计数是"core 是全进程快照"的定量证明：单线程的 core 只有 1 条（项目 1），死了一个线程不代表别的线程不在场——它们的寄存器与栈都在 core 里，随时可 `thread N` 切过去查。

### 竞态设计：为什么 2 号要"提前踩雷"

源码让 worker 2 在循环第 2 轮就崩，而 worker 1/3 要跑满 8 轮（每轮 300ms）——这样崩溃瞬间其余线程必然还在 usleep 里，快照收全 4 份 NT_PRSTATUS。

若把踩雷放到循环末尾，worker 1/3 可能先退出，崩溃时只剩 2 线程（实测出现过 NT_PRSTATUS × 2 的样本）——线程退出的时序竞态会让"快照收全"变成赌运气。生产事故的 core 同理：崩得越晚，快照越不完整。

## Pitfalls & Q&A

- **现象：`info threads` 里找不到带 `*` 的线程**。极少数情况（信号被处理线程转发）`*` 可能不在真凶身上。解法：结合 NT_SIGINFO（core notes 区里记录信号详情的条目）与各线程 bt 的业务合理性交叉判断。
- **现象：`thread apply all bt` 输出上千行刷屏**。大服务几十上百线程。解法：`thread apply all bt 3` 限深（本案做法），只看每线程 #0；可疑线程再 `thread N` 深挖。
- **现象：崩溃线程的局部变量读出来是别的线程的数据**。当前帧切错了——`thread N` 后要重新 `frame 0`；且局部变量的 DWARF 位置（编译器输出的调试信息格式，gdb 靠它把变量名映射到栈帧内的存放位置）属于线程自己的栈。解法：先 `thread` 不带参数确认当前线程，再取数。

**Q1：主线程停在 futex 等待，它"清白"吗？** 停在 join 的等待原语说明崩溃瞬间它在合法等待——但"谁让 worker 崩"的因果链可能经过主线程下发的任务。本案是纯 NULL 解引用（worker 自含），竞态型事故要沿共享数据继续追（项目 19 的死锁/竞态视角）。

**Q2：`*` 标记和"收到信号的线程"是什么关系？** 致命信号由内核投递给某个线程（默认进程内任意一个，硬件异常类如 SIGSEGV 则精确投递给肇事线程），core 记录投递目标，gdb 停在它身上。SIGSEGV 的 `*` 几乎总是真凶；SIGABRT（项目 15）则可能是 abort 发起线程。

**Q3：NT_PRSTATUS 计数比预期少说明什么？** 说明有线程在崩溃前退出了——快照定格的是"瞬间"不是"编制"。排查多线程事故时要意识到：core 里看不到的线程不是不存在过，只是走早了。

**Q4：怎么把全景 bt 存档给团队？** `thread apply all bt` 的输出重定向进文件（本案 logs/allbt.txt），配合 `info threads` 与 NT_PRSTATUS 计数，一份多线程事故报告的三件核心证据就齐了。
