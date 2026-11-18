# 02 · core dump 机制解剖：内核如何把进程尸体写成文件

> 本实验拆开 core dump 的机制层：内核如何用 core_pattern 决定 core 的命名与去向、管道 handler 的接入契约、以及 core 文件内部 notes 区里记录的寄存器快照与死亡证明。三个真实崩溃程序在一台真实改写内核参数的特权容器里完成演示，所有结论都来自真实输出。

## Background

项目 1 里把闸门拨开（`ulimit -c unlimited`），core 就落在了当前目录、名字就叫 `core`——这个"默认行为"是谁定的？

生产服务器上的崩溃通常不是这样：有的发行版 core 进了 `/var/lib/systemd/coredump` 并打了压缩包，有的服务器崩溃后压根找不到任何 core 文件。同样的程序、同样的崩溃，结果不同。

差别都在一个文件：`/proc/sys/kernel/core_pattern`——内核写 core 前唯一询问的配置。读懂它，"core 去哪了 / 为什么没有 core"就从猜变成查。

## What

core_pattern 是内核的转储去向模板：一个**全局**内核参数（不按容器隔离，全机共享一份），值要么是文件路径模板，要么是以 `|` 开头的用户态命令。

模板里的 `%占位符` 由内核在写盘瞬间展开。最常用的四个：

| 占位符 | 含义 | 展开示例 |
|:---|:---|:---|
| `%e` | 程序名 | `crash_a` |
| `%p` | 进程 PID | `68` |
| `%s` | 杀死进程的信号编号 | `11` |
| `%t` | 时间戳（Unix 秒） | `1794416073` |

可以把 core_pattern 想象成一张出殡流程单：决定尸体送到哪个太平间、档案怎么编号。但和普通流程单不同的是，它还有一种"直接移交"模式——`|command` 会把 core 的字节流从管道喂给用户态进程的 stdin，systemd-coredump 接管所有 core 靠的就是这个模式。

从崩溃到落盘再到解剖的完整决策链：

![core dump 去向决策链：do_coredump 读 core_pattern 分发到文件模板或管道 handler，core 文件内部是 notes 区](images/core_mechanism.svg)

上图怎么读：主路径（SIGSEGV → do_coredump → core_pattern → 文件模板 → core 文件 → readelf/gdb）是默认走向。

分支边展示管道模式：core_pattern 以 `|` 开头时，字节流改喂用户态 handler。

namespace（Linux 内核把进程、挂载等资源隔离成独立视图的机制：容器就是一套这样的隔离环境，宿主机本来的那套全局环境叫初始 namespace）在管道模式里是关键词——本机内核对容器 namespace 拒绝了这条路，卡片里有记录。

core 文件内部不是黑盒：notes 区一条条 note 都能被 `readelf -n` 读出来。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/02_core_mechanism/images/core_mechanism.html)
> （或本地打开 [`images/core_mechanism.html`](images/core_mechanism.html)）。

## When to Use

读懂这一层在三件事发生时是刚需：

- 生产服务器崩溃后找不到 core——需要判断它去了哪、为什么没生成
- 要定制 core 收集——文件名带时间戳防覆盖、或用管道模式压缩归档
- 只想从 core 拿基本事实（哪个信号、哪个地址、几条线程）而不启动 gdb

反过来，本地开发环境 gdb 够用时不必折腾这层配置。

| 收集方式 | 差异 | 什么时候选它 |
|:---|:---|:---|
| 文件模板（默认） | 内核直接写文件，占位符控制命名 | 单机开发、简单服务器 |
| 自建管道 handler | core 字节流交给自己写的脚本 | 定制压缩/上传/告警 |
| systemd-coredump | 工业级 handler：journal 存储、压缩、保留策略、coredumpctl 查询 | 现代发行版默认，生产推荐 |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪。本实验需要 `--privileged`（core_pattern 是全局内核参数，特权容器才能改；脚本退出时自动恢复原值）。宿主机执行 `./run.sh all`，脚本自动进容器。

**第一步：文件模板模式——内核实时展开占位符命名**（`./run.sh pattern` 单独可跑）：

```text
=====> [enter-container] 宿主机没有 gdb —— 送进 gdb-lab:ubuntu24（--privileged：改 core_pattern 必须）
  ⚠️  core_pattern 是全局内核参数：修改影响整台内核（所有容器共享），退出时恢复为 [core]

=====> [pattern] 文件模板模式：core_pattern = /work/cores/core.%e.%p
  ✅ 已设置 = /work/cores/core.%e.%p（%e=程序名 %p=PID，由内核实时展开）
./run.sh: line 48:    27 Segmentation fault      (core dumped) ./crash_a
  ✅ 文件名由内核展开生成：core.crash_a.27（404K）
  ELF 64-bit LSB core file, ARM aarch64, version 1 (SYSV), SVR4-style, from './crash_a', ...
  ⚠️  file 能读出进程身份（execfn/uid），但 file 5.45 不显示信号名 —— 信号证据在 notes 区，见 notes 步骤
```

**第二步：管道模式——本机内核的真实反应**（`./run.sh pipe`）：

```text
=====> [pipe] 管道模式：core_pattern = |bin/save-core.sh %e %p %s %t
  ✅ 已切换为管道模式 = |/work/bin/save-core.sh %e %p %s %t
./run.sh: line 65:    57 Segmentation fault      ./crash_a
  ⚠️  注意 shell 提示只有 Segmentation fault，没有 (core dumped) 后缀 —— core 被内核拒了
  ---- dmesg 里的内核拒绝日志（core_pattern 管道 helper 只认初始 namespace） ----
  │ [10574.400237] coredump: 57(crash_a): core_pattern handlers not supported in namespaces
  │ [10574.400265] coredump: 57(crash_a): format_corename failed, aborting core
  ⚠️  privileged 容器能改全局 core_pattern，内核因此拒绝在非 init namespace 里起管道 handler
  ✅ 容器 namespace 里管道模式不可用 —— 这正是生产容器环境的真实约束，不是实验失败
```

诚实预期：`Segmentation fault` 后有没有 `(core dumped)` 后缀本身就是信息——有后缀表示 core 落盘成功，没有表示转储被拒。

管道模式在容器里被拒是本实验的预期产出：管道 helper 只认初始 namespace，systemd-coredump 手册明确记载此限制。

输出里的 PID、dmesg 时间戳、%t 展开的 Unix 时间戳（文件名与 handler.log 里的 ts= 值）每次运行都不同；dmesg 取最后 4 条匹配，此前运行的记录也会混在里面，以时间戳最新的一对为准。

**第三步：handler 契约演示——手工把 core 喂给 save-core.sh**（`./run.sh all` 会自动走到这里）：

```text
=====> [handler] handler 契约演示：手工把 core 喂给 save-core.sh（systemd-coredump 的同款接口）
  ✅ 先用文件模式收原料（占位符全家福 %e.%p.%s.%t）= /work/cores/core.%e.%p.%s.%t
./run.sh: line 65:    68 Segmentation fault      (core dumped) ./crash_a
./run.sh: line 65:    69 Trace/breakpoint trap   (core dumped) ./crash_b
  ⚠️  crash_b 死于 SIGTRAP(5)：断点陷阱 —— arm64 上 __builtin_trap 编译成 brk（x86 才是 SIGILL(4)）
  ⚠️  同一源码不同架构信号不同；arm64 上整数除零也不崩（硬件返回 0），所以 crash_b 改用自爆指令
  │ core.crash_a.68.11.1794416073
  │ core.crash_b.69.5.1794416073
  ---- handler 自述（stdout 会被内核丢弃，所以写 handler.log） ----
  │ 2026-11-11 16:54:33 handler: 收到 crash_a 的 core (pid=4242 sig=11 ts=1794416073) -> crash_a.pid4242.sig11.1794416073.core
  │ 2026-11-11 16:54:33 handler: 收到 crash_b 的 core (pid=4242 sig=5 ts=1794416073) -> crash_b.pid4242.sig5.1794416073.core
  ✅ handler 契约验证：argv 收占位符、stdin 收 core 字节流、落盘 cores_dump/
```

文件名 `core.crash_a.68.11.1794416073` 就是 `%e.%p.%s.%t` 的内核展开——两个程序两种信号（11 与 5）各留一份档案。

## How It Works

### do_coredump 的决策链

进程死于信号后，内核在 `do_coredump`（内核转储的入口函数）里走完三道闸门（项目 1 讲过的 ulimit / 文件系统状态，加上本篇的主角 core_pattern），然后看 core_pattern 的第一个字符：`|` 开头走管道，否则按文件模板逐段展开 `%占位符` 后写盘。

`%s` 展开的数字就是信号编号，也是退出码 `128+N` 的那个 N——`core.crash_a.68.11.1794416073` 里的 11，与项目 1 输出里见过的退出码 139（128+11）是同一件事的两种写法：shell 报的退出码与文件名里的信号编号，来自同一个信号。

### 管道 handler 的契约与生产真身

handler 的接入契约只有三条：argv 收占位符展开值、stdin 收 core 字节流、跑在崩溃进程的 namespace 里且 stdout/stderr 被丢弃（所以 save-core.sh 把痕迹写进 handler.log）。

Quick Start 第三步手工喂流，验证的就是这套契约——systemd-coredump、apport 的接入面完全相同。

本机内核拒绝了容器里的管道 helper，原因写在 systemd-coredump(8) 手册的 Containers 一节：core_pattern 是全局参数，管道 helper 只认初始 namespace。

生产上的正确姿势是把管道 handler 设在**宿主机**（初始 namespace）上，由它统一收集宿主与容器的 core。更新的内核正在用 coredump socket（AF_UNIX 套接字，2025 年合入）原生解决这个限制。

### core 文件解剖：notes 区

ELF core 文件由两部分组成：PT_LOAD 段逐页记录内存映像，PT_NOTE 段记录结构化快照——`readelf -n` 读出的就是后者。

下面的真实输出来自第三个演示程序 crash_thread.c：主线程停在 pthread_join 里等待，worker 线程解引用 NULL 崩溃，由 ./run.sh all 的 [notes] 步骤生成：

```text
  │ Displaying notes found at file offset 0x000004d8 with length 0x000011d8:
  │   CORE                 0x00000188	NT_PRSTATUS (prstatus structure)    ← 崩溃线程（worker）的寄存器快照
  │   CORE                 0x00000088	NT_PRPSINFO (prpsinfo structure)    ← 进程名片
  │   CORE                 0x00000080	NT_SIGINFO (siginfo_t data)         ← 死亡证明
  │   CORE                 0x00000180	NT_AUXV (auxiliary vector)          ← 启动参数
  │   CORE                 0x00000260	NT_FILE (mapped files)              ← 文件映射表
  │   CORE                 0x00000210	NT_FPREGSET (floating point registers)
  │   ...第一组以 5 条 NT_ARM_* 体系结构笔记收尾，与断案无关，此处省略...
  │   CORE                 0x00000188	NT_PRSTATUS (prstatus structure)    ← 主线程的，停在 pthread_join 里等
  │   CORE                 0x00000210	NT_FPREGSET (floating point registers)
  │   ...第二组同样以 NT_ARM_* 笔记收尾，此处省略...
  ✅ NT_PRSTATUS × 2：core 是全进程快照，每个线程一份寄存器（本程序正好 2 线程）
```

两条 NT_PRSTATUS 的顺序有讲究：内核把收到致命信号的线程写在最前，gdb 打开这份 core 时默认就停在那条线程上（输出里的 [Current thread is 1 (LWP 116)]）。

NT_PRSTATUS 的 `pr_reg` 字段就是通用寄存器快照，gdb 的 `info registers` 读的正是它——实验里 pc 值与 bt #0 的地址逐位一致，就是"同一份数据两个读者"的实证。

死亡证明在 NT_SIGINFO：gdb 从 core 直读 `$_siginfo.si_signo = 11`、故障地址 `si_addr = 0x0`，不需要源码和符号。

file(1) 能读出进程身份（execfn、uid）但不显示信号名——信号证据要找 NT_SIGINFO。

## Pitfalls & Q&A

- **现象：容器（或 k8s 节点——k8s 即 Kubernetes，容器编排系统）里改了 core_pattern，整台机器的 core 行为都变了**。core_pattern 是全局参数，不按容器隔离。解法：改之前想清楚影响面，改完立即恢复（本实验脚本用 trap 保证退出恢复）。
- **现象：设了管道模式后 core 无声无息地没了**。handler 路径不存在、脚本崩溃、或被内核拒绝，进程照死、core 照没。解法：第一线索在 `dmesg`——拒绝日志、handler 报错都在那里。
- **现象：file 显示 core 是 "core file" 但看不出被什么信号杀死**。file 5.45 不解析 NT_SIGINFO。解法：`readelf -n` 看笔记列表，或 `gdb -batch -ex 'print $_siginfo'` 直读。

**Q1：为什么两线程程序的 core 有两条 NT_PRSTATUS？** core 是全进程快照：每个线程的寄存器各存一份，后续多线程断案靠它分辨真凶线程（见项目 17）。

**Q2：生产服务器 core 常见消失的三个原因？** 一，core_pattern 被管道 handler 接管（systemd-coredump/apport），core 进了归档库而不是当前目录；二，ulimit -c 为 0（或 systemd 服务的 LimitCORE=0）；三，落盘目录磁盘满或无写权限。

容器环境追加一条：内核拒绝非初始 namespace 的管道 helper。

**Q3：为什么 arm64 上 `42/0` 不崩？** aarch64 的整数除法指令除零时返回 0 不抛异常，x86 才触发 SIGFPE——信号语义存在架构差异。

`__builtin_trap` 同理：arm64 编译成 brk 指令（SIGTRAP，5 号），x86 编译成 ud2（SIGILL，4 号）。crash_b 的输出会告诉你本机是哪一种。

**Q4：handler 日志里的 pid=4242 是真的吗？** 不是。契约演示里是手工编造的假值；真管道模式时这些数字由内核展开占位符填入，是真 PID、真信号、真时间戳。
