# 20 · systemd-coredump 与 coredumpctl：生产服务器的 core 管家

> 项目 1-19 的 core 都是自己落盘的裸文件（core_pattern=core）；生产服务器上你看到的往往不是它——systemd-coredump（systemd 的 core 转储管家）通过管道模式把所有转储收编进 journald，用 coredumpctl 统一管理。本实验在真实 Lima VM（Ubuntu 24.04，已装 systemd-coredump）里崩一次，走完 coredumpctl 四连（list/info/dump/gdb），并验证"导出的 core 文件与裸模式格式完全相同"——两种形态，一套 gdb 手法。

## Background

按项目 2 学的 core_pattern 机制，裸模式把 core 写到当前目录——开发机好使，生产服务器上却不灵：多进程同时崩会互相覆盖、磁盘被 GB 级 core 塞满、core 散落各处没有登记。

systemd-coredump 是 systemd 生态的解法：core_pattern 被它设为管道模式（`|/usr/lib/systemd/systemd-coredump …`）。

内核把 core 字节流喂给它的进程。

它压缩（zstd）、登记（journal）、按保留策略归档。你见到的生产 core 常常"不在当前目录"，就是这个管家在运作。

会用 coredumpctl，生产 core 从"找不到/打不开"变成"list 一查、gdb 一键进入"——老手法（项目 1-19 全部）无缝衔接。

## What

coredumpctl 是 systemd-coredump 的命令行前端，四个子命令覆盖 core 的全生命周期：

| 子命令 | 作用 | 本实验对应 |
|:---|:---|:---|
| `list` | 崩溃登记表（时间/PID/信号/存储状态） | 定格两次 SIGSEGV |
| `info` | 单次崩溃完整元数据 | Signal: 11 (SEGV)、cgroup 路径、存储位置 |
| `dump -o 文件` | 从 journald 导出为普通 core 文件 | /tmp/exported.core（270KB） |
| `gdb` | 一键进入带符号调试会话 | bt 直达 crashme.c:8 |

可以把 coredumpctl 想成"法证科的档案管理员"：裸模式是尸体直接放停尸房（你自己登记、自己查），systemd-coredump 是法证科收编——编号入库、压缩归档、调阅一键完成。

但和档案室不同的是，两种模式产出的 core 文件格式完全相同（ELF core），项目 1-19 的全部 gdb 手法对管家导出的文件照样适用。

真实生产路径（Lima VM 内）的转储与取用：

![systemd-coredump 模式：SIGSEGV 经管道模式被 journald 收编，coredumpctl 四连取用](images/coredumpctl.svg)

上图怎么读：主路径走 systemd-coredump 模式（生产默认）——SIGSEGV → core_pattern 管道 → zstd 入库 → coredumpctl 四连 → 一键调试。上方裸模式泳道（项目 1-19 的路径）作对照。rose 卡片是生产取舍。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/20_coredumpctl/images/coredumpctl.html)
> （或本地打开 [`images/coredumpctl.html`](images/coredumpctl.html)）。

## When to Use

三件事发生时，coredumpctl 是第一入口：

- 生产服务器崩了但"找不到 core 文件"——`coredumpctl list` 一查便知（多半被管家收编了）
- 要从 journald 里导出 core 给没装 systemd 的分析机——`dump -o` 一条命令
- 多次崩溃要挑最新/按 PID 过滤——`list` 的登记表比翻目录快

什么时候不需要：容器内自控路径（core_pattern 自己管）、目标机器没有 systemd——裸模式（项目 2 的 core_pattern 知识直接适用）。

| 形态 | core 去向 | 取用入口 |
|:---|:---|:---|
| 裸 core_pattern（项目 1-19） | 当前目录/core | gdb 手动对文件 |
| systemd-coredump（本案） | journald（zstd 压缩） | coredumpctl 四连 |

## Quick Start

前置条件：Lima 已装（本机已有 cka-vm，Ubuntu 24.04.5）；脚本会自动启动 VM、检查/安装 gdb/gcc/systemd-coredump（VM 内 apt）。宿主机执行 `./run.sh all`——崩溃发生在 VM 内部（真实 systemd 生产路径），全程约 1 分钟。

**第一步：VM 内崩溃，管家收编**（`./run.sh crash`）：

```text
=====> [crash] VM 内编译并崩溃：systemd-coredump 接管转储
  ✅ 编译完成（VM 内 ~/work/crashme）
  │ |/usr/lib/systemd/systemd-coredump %P %u %g %s %t 9223372036854775808 %h %d
  │ Tue 2026-11-17 17:09:15 UTC 9533 501 1000 SIGSEGV present  /home/…/work/crashme 15.2K
  ✅ coredumpctl list 可见本次崩溃（journald 收编，不再有裸 core 文件）
```

**第二步：四连取用**（`./run.sh analyze`）：

```text
=====> [info] coredumpctl info：崩溃元数据（信号/PID/时间/栈摘要）
  │            PID: 9533 (crashme)
  │         Signal: 11 (SEGV)
  │        Storage: /var/lib/systemd/coredump/core.crashme.501.….zst (present)
  │        Message: Process 9533 (crashme) of user 501 dumped core.
  │                 Stack trace of thread 9533: ...

=====> [dump] coredumpctl dump：把 journald 里的 core 导出为普通文件
  │ -rw-r--r-- 1 root root 270336 Nov 17 17:09 /tmp/exported.core
  ✅ 导出成功 —— 项目 1-19 的所有 gdb 手法都能直接用于这个导出的 core

=====> [gdb] coredumpctl gdb：一键进入带符号的调试会话
  │ (gdb) #0  0x0000c6fad6680924 in main () at /home/…/work/crashme.c:8
  ✅ coredumpctl gdb：一键进入调试会话，bt 直达 crashme.c
```

诚实预期：VM 内首次运行会先跑 apt 安装（gdb/gcc/systemd-coredump，约 1-2 分钟）；`coredumpctl` 需要 sudo（lima 默认用户不在 systemd-journal 组）；

crashme.c 在 VM 内的 ~/work 生成（源码即脚本 heredoc，宿主机目录只有 run.sh）。

`Storage` 行的 zst 后缀就是 zstd 压缩的标记。

## How It Works

### 手动断案：从登记表到一键会话

四连的每一步都在"少敲一条命令"。

`coredumpctl list` 是崩溃登记表——时间、PID、信号、存储状态（present = 已入库）一目了然，多行可按时间/PID/程序名过滤。

`coredumpctl info crashme` 展开单次崩溃的完整元数据：Signal: 11 (SEGV)（死因）、cgroup 路径（哪个容器/服务崩的）。

Storage 行给出 zst 归档的实际路径——这一行让"core 到底存哪"不再是谜。

`coredumpctl dump crashme -o /tmp/exported.core` 把 zst 归档解压导出为标准 ELF core。

**项目 1-19 的全部 gdb 手法（bt/逐帧/取证/遗言挖掘）对它无缝适用**——这就是管家的价值：不是替代 gdb，是把"找到可用 core"的摩擦降为零。

`coredumpctl gdb crashme` 则更进一步：自动定位最新匹配的 core 与对应二进制，直接进入调试会话。

bt 第一帧就是 `main () at crashme.c:8`——连"gdb 对哪个文件"都不用敲。

### 管道模式的生产形态

项目 2 讲过 core_pattern 的管道模式原理：内核把 core 字节流从 stdin 喂给用户态进程。systemd-coredump 正是这个管道的工业级实现。

它收下字节流后做四件事：补全元数据（cgroup、boot id）、zstd 压缩、写入 /var/lib/systemd/coredump/、向 journal 登记一条记录（含栈摘要）。保留策略（默认保留最近若干份）也由它管理。

与裸模式的取舍：有 systemd 的宿主机/VM 上它是默认且最优（管理成本为零）；容器内自控路径（core_pattern 自己管）时裸模式更直接。

两者产出的 core 文件格式完全相同——ELF core——项目 1-19 的手法无缝衔接。

### limactl 编排：本脚本的宿主机路径

本案的崩溃发生在 VM 内部，宿主机脚本通过 `limactl shell` 三段编排：VM 内编译崩溃 → VM 内 coredumpctl 四连取证 → 宿主机只做日志收集。

工具自检（gdb/gcc/systemd-coredump 缺即 apt 装）让 VM 从裸 Ubuntu 自动就绪——生产 VM 的初始化脚本就是这个思路。

## Pitfalls & Q&A

- **现象：`coredumpctl list` 报 "No journal files were opened due to insufficient permissions"**。当前用户不在 systemd-journal 组，看不到系统级日志。解法：加 `sudo`（本案做法），或 `usermod -aG systemd-journal $USER` 后重新登录。
- **现象：`Storage: none`（info 里）**。转储被 systemd-coredump 处理但没落盘——可能是 ProcessSizeMax=0（默认限 1GB）或 KeepUnits 配置。解法：查 /etc/systemd/coredump.conf 的 ProcessSizeMax/MaxUse。
- **现象：容器里 systemd-coredump 装了却不工作**。容器通常没有 systemd PID 1，coredumpctl 的 journal 联动失效。解法：容器内用裸 core_pattern（项目 2 的做法）+ 自建转储脚本，或把 core_pattern 指向宿主机统一管家。

**Q1：systemd-coredump 与裸模式能共存吗？** core_pattern 是全局唯一的：设了管道模式就没有裸 core 文件，反之亦然。混合部署的常见做法是宿主机统一管道模式，容器内把宿主机的 /var/lib/systemd/coredump 挂载进来共享管家。

**Q2：`dump -o` 导出的 core 和裸模式生成的 core 有什么区别？** 零区别——都是标准 ELF core（只是经过了 zst 解压）。这就是"两套形态、一套手法"的底气：项目 1-19 的所有取证（bt/NT_PRSTATUS/遗言挖掘）原样适用。

**Q3：生产 core 会保留多久？** systemd-coredump 默认保留策略受 /etc/systemd/coredump.conf 的 MaxUse（磁盘配额）与 keep-free 控制，超限按时间淘汰旧的。

`coredumpctl list` 里 Storage 列若显示 missing，就是那份 core 已被淘汰——取证要趁早。



**Q4：容器里的崩溃 core 能被宿主机的 systemd-coredump 收编吗？** 可以——core_pattern 是宿主机内核全局参数，容器内进程崩溃同样走管道。

systemd-coredump 按 cgroup 记账区分来源（info 里的 Control Group 行就是证据）。这正好是项目 2"core_pattern 全局生效"的正面应用。
