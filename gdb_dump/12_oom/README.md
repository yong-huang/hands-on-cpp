# 12 · 内存耗尽与 OOM：有 core 与没 core 的两种死法

> 内存耗尽有两种死法，取证方式完全不同：案 A 里 malloc 失败返回 NULL，用户代码没检查就解引用——SIGSEGV，**有 core**；案 B 里持续泄漏撑爆 cgroup 限额，内核 OOM Killer 直接 SIGKILL——**没有 core**。本实验两种都真实触发（案 A 用 ulimit -v 制造确定性失败，案 B 用 --memory=100m 的独立容器被内核击杀），并给出判别法：有 core 查代码，没 core 查平台（OOMKilled 状态、容器日志、dmesg）。

## Background

内存耗尽的告警通常是"服务消失了"。消失有两种：一种是进程自己崩了（崩溃现场有 core 可查），另一种是被内核击杀（进程连崩的机会都没有）。

分不清这两种死法，排查就会走进死胡同：拿 OOM Kill 的服务去找 core，找不到；给 SIGSEGV 的服务查 OOM 日志，也对不上。

方向错了，再多日志都是噪音。

判别的钥匙在平台证据里：容器的退出状态（OOMKilled 标志）、内核的 OOM 记录（dmesg）、以及"有没有 core 文件"本身。

本实验把两种死法各造一遍，把判别链走全。

## What

两条死亡路径的分野在于**谁来执行终结**：

- 案 A：malloc 失败返回 NULL 是 glibc 给用户代码的信号（overcommit——超额提交——机制下 Linux 倾向答应几乎所有申请，真正的失败发生在内存真正用尽时）。

用户代码若不检查，解引用 NULL 就是普通 SIGSEGV——信号机制完整走一遍，core 照常生成。
- 案 B：物理内存（或 cgroup 限额）真正耗尽时，内核 OOM Killer（out-of-memory killer，内核里挑选并击杀进程的机制）直接发 SIGKILL。

SIGKILL 不可捕获、不可阻塞，进程被立即回收——根本不进信号处理，转储无从谈起。

可以把两者想成同一栋楼里的两种意外：案 A 是"电梯故障被困"（信号机制还能派救援队记录现场），案 B 是"整栋楼拆除"（记录设备一起消失）。但和楼不同的是，拆楼的证据留在拆迁记录里——OOMKilled 状态与 dmesg 就是内核的拆迁台账。

两案的对照：

![两种内存耗尽的死法：案 A malloc NULL 解引用有 core，案 B OOM Killer 无 core，判别后修复分向](images/oom.svg)

上图怎么读：上下两条泳道各走一条死亡路径——案 A 沿"malloc 返回 NULL → 解引用 → SIGSEGV core"取证；案 B 沿"泄漏 → cgroup 超限 → OOM Killer → 无 core"查平台证据。两条路在"死法判别"汇合，修复方向分向：判空 fast-fail 对修泄漏限流。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/12_oom/images/oom.html)
> （或本地打开 [`images/oom.html`](images/oom.html)）。

## When to Use

三件事发生时，判别法直接用：

- 服务"无故消失"、退出码 137——先查 OOMKilled，别急着找 core
- 内存告警后出现崩溃 core——判别 malloc 失败路径是否被走过（bt 里找 NULL 解引用特征）
- 写内存密集服务——理解两种失败的取证差异，决定日志与监控布点

什么时候不需要：内存尚未紧张时的常规排查；以及已部署 ASan/valgrind 的开发环境（泄漏在测试期即被拦截）。

| 死法 | 信号 | core | 证据链 |
|:---|:---|:---|:---|
| malloc NULL 解引用（案 A） | SIGSEGV(11) | 有 | bt 定位检查缺失行 |
| cgroup OOM Kill（案 B） | SIGKILL(9) | 无 | OOMKilled + 容器日志 + dmesg |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`：脚本编排三条腿——案 A 在容器内崩出 core，案 B 由宿主机 docker 管理 OOM 容器，断案再进容器。

编译警告 `-Wuse-after-free`（本案实际是 use-after-null，gcc 同类提示）属预期。

**第一步：案 A——malloc NULL 解引用，有 core**（容器内）：

```text
=====> [crashA] 案 A：ulimit -v 限虚拟内存 → malloc 返回 NULL → 解引用（139 + core）
  ✅ 案 A：exit 139，core 落盘（malloc NULL 解引用——有 core 的死法）
  ---- 程序自述 ----
  │ null 模式：申请 1GB，失败返回 NULL
  │ malloc 返回 NULL——检查缺失，接下来解引用它
  │ 触碰 p[0]（NULL 检查缺失的代价）
```

**第二步：案 B——泄漏撑爆 100MB 容器，无 core**（宿主机 docker）：

```text
=====> [crashB] 案 B：独立容器限 100MB 内存 → 泄漏至 OOM Killer 击杀（137、无 core）
  ✅ 案 B：exit 137，docker inspect OOMKilled=true（无 core 的死法）
  ✅ 案 B：没有生成任何 core（OOM Kill 不产生转储）
  ---- 泄漏进程的最后时刻（容器日志尾部） ----
  │ round 4: 已占 32MB
  │ round 5: 已占 32MB
  │ round 6: 已占 32MB
```

**第三步：断案与内核佐证**（`./run.sh all` 的收尾）：

```text
=====> [analyzeA] 案 A 断案：NULL 检查缺失行的定位
  │ #0  0x0000aaaadaa7097c in main (argc=2, argv=0xffffe3823148) at oom_demo.c:17
  ✅ 案 A：崩溃行 oom_demo.c:17（p[0]='X'）—— malloc NULL 检查缺失

=====> [oomlog] 内核侧佐证：OrbStack VM dmesg 的 OOM 记录（节选）
  │ Memory cgroup out of memory: Killed process 30229 (oom_demo) ...
```

诚实预期：案 A 的崩溃行号（oom_demo.c:17）稳定，地址随机。

案 B 的 round 数随限额与分配节奏变化（本例 6 轮 ≈ 96MB 触顶）；dmesg 三行含时间戳与 cgroup 路径，属内核原文节选。案 B 那个容器用完即删（docker rm），不留残留。

## How It Works

### 案 A 断案：NULL 家族的又一次出场

core 的 bt 直指 oom_demo.c:17 的 `p[0] = 'X'`——NULL 解引用，si_code 为 MAPERR（项目 4 的定性规则照常适用）。

与前例不同处只在因果链的起点：p 为什么是 NULL？答案是 ulimit -v（限制进程可用的虚拟地址空间）让 1GB 的申请直接失败，malloc 返回 NULL 而代码没检查。

生产上这一案的真实形态通常是"内存慢慢耗尽后，某次大分配失败返回 NULL，某行没判空的代码崩了"——崩溃点（解引用行）与根因（内存耗尽）依旧分离，bt 只负责第一层。ulimit -v 在这里是确定性造失败的开关：比真实耗尽安全（不会误伤宿主），比 cgroup 简单（无需第二个容器）。

### 案 B 取证：没 core 时的三件套

**第一件：OOMKilled 状态**。`docker inspect <容器> --format '{{.State.OOMKilled}}'` 输出 true——这是容器运行时给出的官方结论，由 docker 读取内核的退出信息得来，优先级高于一切猜测。

**第二件：容器日志**。泄漏进程的最后时刻定格在 `docker logs`（本案脚本重定向到 logs/oom_container.log）：round 6 的打印之后戛然而止——死前还在正常工作，这是 OOM Kill 的典型画像（对比 SIGSEGV：死前会有崩溃现场）。

**第三件：dmesg**。内核的 OOM 记录写进内核日志（本案通过特权容器读取 OrbStack VM 的 dmesg）：

```text
oom_demo invoked oom-killer: gfp_mask=0xcc0(GFP_KERNEL), order=0, ...
Memory cgroup out of memory: Killed process 30229 (oom_demo) ...
```

第二行的 "Memory cgroup out of memory" 点明死因是 cgroup 限额（而非整机内存不足），"Killed process (oom_demo)" 点名受害者。三件套合起来，没 core 也能把案子办成铁案。

### overcommit：为什么"申请 1GB"平时不会失败

Linux 默认允许 overcommit（超额提交）：malloc 报出的地址空间先记账、后兑现，物理页在首次触碰时才真正分配。

这让"申请成功"与"内存够用"脱钩——大多数失败直到 memset 触碰时才暴露（那时触发的是缺页，内核要么兑现页、要么 OOM Kill，很少让 malloc 返回 NULL）。案 A 用 ulimit -v 关掉这个缓冲：地址空间配额直接卡死申请，malloc 才可靠地返回 NULL。

生产上"malloc 返回 NULL"最常见于 32 位进程、大池预留与 close-on-exec 的内存核算环境，64 位裸奔服务里反而少见——这也是为什么很多代码不判空还能活很久。

## Pitfalls & Q&A

- **现象：给容器限内存后服务崩溃，退出码 137，找不到 core**。OOM Kill 不产生转储（SIGKILL 不可捕获且物理内存已尽）。解法：`docker inspect` 查 OOMKilled；要留现场就调大限额让其改走 SIGSEGV 路径，或部署早期告警（内存水位监控）。
- **现象：ulimit -v 限制后程序在奇怪的深处崩了（glibc 内部）**。-v 限制的是虚拟地址空间，glibc 自身分配的辅助结构也会失败，崩点可能在 malloc 内部。解法：配额放大到"业务申请必然失败、glibc 开销仍然够用"的区间（本案 500MB 对 1GB 申请）。
- **现象：dmesg 里找不到 OOM 记录**。内核日志按环形缓冲轮转，久远的记录被覆盖；或容器运行时的 OOM 走了 cgroup v2 的不同记账路径。解法：以 OOMKilled 状态为准，dmesg 是加分项不是必需品。

**Q1：为什么 OOM Killer 杀的是"看起来无辜"的进程？** 它按 oom_score 挑选牺牲品（内存占用大、刚启动的优先）。生产上曾出现"杀错人"的著名案例（杀掉 SSH 守护进程），运维上可用 oom_score_adj 调权。

判别"被 OOM 杀"时也要核对死者是不是真凶——本案泄漏进程占满限额，确实是它。

**Q2：malloc 返回 NULL 后正确姿势是什么？** 立即放弃或退出（fast-fail）：打日志带申请尺寸后 exit。带病运行（跳过初始化继续跑）会把崩溃推迟到更难查的地方——本项目后写的"检查缺失"案例就是反面示范。

**Q3：容器 --memory=100m 与 ulimit -v 500000 的区别？** 前者限物理内存（cgroup 记账，含页缓存），超限由 OOM Killer 击杀；后者限虚拟地址空间（进程级），超限是 malloc 返回 NULL。两者的失败形态正好对应本案两案——选哪个取决于想模拟哪种生产故障。

**Q4：案 B 的泄漏进程被杀时，已分配的 96MB 去哪了？** 随进程整体回收——OOM Kill 之后内核释放该进程的全部内存。泄漏的危害从来不是"内存丢了"，而是"占着不放逼死别人或逼死自己"：cgroup 限额下逼死自己（本案），整机无限额下逼死无辜（Q1 的杀错人场景）。
