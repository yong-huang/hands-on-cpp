# 19 · 死锁触发 abort：给"不崩的病"拍遗照

> 死锁（deadlock，两个执行流互相持有对方需要的锁、永远等下去的状态）是唯一"崩不了"的故障——没有信号、没有 core、进程永远挂着。本实验构造经典的 AB-BA 死锁（T1 持 A 等 B、T2 持 B 等 A），用 watchdog（看门狗——本案由 main 线程兼任，5 秒超时判定异常）主动 `abort()` **拍下遗照**——SIGABRT core 把互等现场完整定格；断案用 `mutex.__owner` 字段指认持有人（A→T1、B→T2），等待环闭合。

## Background

死锁的进程表现是"挂起"：CPU 占用趋近零、响应消失、但不退出也不崩溃——没有信号产生，默认处置下 core 永远不会出现。

没有拍照手段时，线上死锁的处置是"重启了事"：重启解决症状，AB-BA 的加锁顺序 bug 留在代码里等下次。更有价值的处置是**定格现场**——把互等的两个线程连同它们手里的锁一起拍下来。

内核不给的，应用自己造：watchdog 线程定时检查"关键路径是否还活着"，超时即判定异常并 `abort()`——SIGABRT 触发正常转储，core 把死锁瞬间定格成可分析的证据。这是生产服务（数据库、中间件）内置看门狗的通用原理。

## What

死锁的判定特征在 core 里一眼可辨：`thread apply all bt` 显示**多个线程各卡在一个锁上，且持有的锁恰好是别人等的**——等待关系成环。

定位环的钥匙是 `pthread_mutex_t` 的 `__owner` 字段：glibc 在锁被持有时把持有线程的 LWP（内核线程 ID）写进这个字段。core 定格了每个锁的记账，于是"A 被谁持有、B 被谁持有"可以从 core 直接读出。

可以把死锁想成两辆车在窄桥两端互相让路：都停在原地等对方先退。

但和让路不同的是，每辆车都"记得"自己拿着什么（锁的 __owner 字段有车牌号）——拍下现场就能画出完整的等待环。

死锁的拍照与断案流程：

![AB-BA 死锁：两线程互等成环，watchdog 超时 abort 拍照，__owner 对账闭合等待环](images/deadlock.svg)

上图怎么读：上下两条泳道是两线程的持锁路径——T1 持有 A 去拿 B（卡在 :19）、T2 持有 B 去拿 A（卡在 :28），互等成环。watchdog 泳道是拍照者：5 秒无进展即 abort → SIGABRT core。取证卡强调三步断案法。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/24_deadlock_abort/images/deadlock.html)
> （或本地打开 [`images/deadlock.html`](images/deadlock.html)）。

## When to Use

三件事发生时，watchdog 拍照法直接用：

- 服务挂起不响应（CPU 零占用）——主动 abort 换一份死锁 core
- 多锁代码上线前压力测试——内置 watchdog 让死锁在测试环境现形
- 已有"神秘挂起"的历史事故——重启前先 gdb attach 或发 abort 信号留证

什么时候不需要：偶发的短暂锁竞争（wait 时间短且自愈）；单锁系统（无环可成，死锁只可能来自单锁的误用）。

| 死锁证据 | 来源 | 本案对应 |
|:---|:---|:---|
| 两线程各卡在 lock 调用 | thread apply all bt | T1 卡 :19 / T2 卡 :28 |
| 锁的持有人 | mutex.__owner 字段 | A→T1 / B→T2 |
| 等待环 | 两者组合画图 | AB-BA 闭合 |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器（全程约 6 秒——5 秒 watchdog 超时 + abort）。

**第一步：真实死锁与主动拍照**（`./run.sh crash`）：

```text
=====> [crash] AB-BA 死锁 → 5 秒 watchdog abort → SIGABRT core
  ✅ deadlock：exit 134，core 落盘
  ...（bash 一行 Aborted (core dumped) 播报，略）...
  ---- 程序自述（死锁形成过程） ----
  │ T1: 持有 A，去拿 B
  │ T2: 持有 B，去拿 A
  │ watchdog: 超时——判定死锁，abort 拍 core
```

**第二步：全景 bt 与 __owner 对账**（`./run.sh analyze`）：

```text
=====> [allbt] thread apply all bt：两线程互等的全景
  │ Thread 3 (LWP 17)：#0 futex_wait … futex_word=0xaaaacd420048 <B>   ← T2 等的是 B
  │ Thread 2 (LWP 18)：#0 futex_wait … futex_word=0xaaaacd420018 <A>   ← T1 等的是 A
  │ #4  t1_body () at deadlock.c:19    ← T1 的业务行
  │ #4  t2_body () at deadlock.c:28    ← T2 的业务行
  ✅ 互等全景：T1 卡在 :19 等 B，T2 卡在 :28 等 A——等待环闭合

=====> [owner] mutex.__owner 指认持有人：谁拿着 A、谁拿着 B
  │ A 的持有者 = LWP 17（T1），B 的持有者 = LWP 18（T2）—— 等待环闭合
```

诚实预期：互等的业务行（:19/:28）与 __owner 的对账关系稳定（A 的 owner 恒为 T2 的 LWP）；地址每次运行不同；LWP 号在容器里每次重置、数值近似稳定，但语义仍是内核线程 ID。futex_word 后的 `<A>`/`<B>` 是 gdb 直接解析出的锁变量名——比裸地址友好得多。

core 约 6 秒生成，脚本内含 5 秒 watchdog 等待，非卡死。

## How It Works

### 手动断案：从 bt 全景到等待环闭合

对 dl 的 core 手动走一遍（transcript 逐字来自真实会话；LWP 与地址每次运行不同）。容器里执行 `gdb -q build/deadlock cores/dl/core`：

**thread apply all bt 全景**：

```text
(gdb) thread apply all bt 4
Thread 3 (LWP 17)：
#0  futex_wait (…, futex_word=0xaaaacd420048 <B>) at …/futex-internal.h:146
#4  t2_body () at deadlock.c:28
Thread 2 (LWP 18)：
#0  futex_wait (…, futex_word=0xaaaacd420018 <A>) at …/futex-internal.h:146
#4  t1_body () at deadlock.c:19
(gdb)
```

每线程 #0 的 `futex_word=<变量名>` 直接告诉你它在等哪把锁（gdb 解析出了锁变量的符号名）——T3 等 B、T2 等 A。

#4 的业务行（:28/:19）说明它们各自"拿到第一把锁之后"卡在这里。

**__owner 对账**：

```text
(gdb) print ((pthread_mutex_t*)&A)->__data.__owner
$1 = 17
(gdb) print ((pthread_mutex_t*)&B)->__data.__owner
$2 = 18
(gdb)
```

A 的 owner = LWP 17（即 T2），B 的 owner = LWP 18（即 T1）。

与 bt 对账：T1 持有 A 去等 B，T2 持有 B 去等 A——**等待环闭合**。glibc 在每次 lock 成功时把持有者 LWP 写进锁对象，死锁瞬间这个记账被 core 冻结。

### watchdog 拍照法的生产形态

本案的 watchdog 是 main 线程 sleep(5) 后 abort——生产形态是心跳检测：工作线程定期"喂狗"，watchdog 发现超时即判定异常并 abort（或只记录现场后继续跑）。

关键设计是 abort 的时机：必须在互等现场仍在时拍照——本案 5 秒远大于死锁形成时间（1 秒），现场新鲜。

abort 产生的 SIGABRT core（项目 10/15 同款机制）把**全部线程**定格：两个互等线程、它们的栈、以及所有锁对象的记账。

断案三步法（全景 bt → __owner 对账 → 等待环）在项目 17 的多线程基础上增加了锁对象的取证维度。

### AB-BA 的修复方向

等待环闭合后，修复方向按环的成因给：统一加锁顺序（都先 A 后 B，环无法闭合）；`pthread_mutex_trylock` 加超时 fallback（拿不到就放掉手里的重试）；缩小锁粒度（持锁时间窗越短，环越难闭合）。

三者中"顺序统一"成本最低——本案把 T2 的加锁顺序翻转即根治。

## Pitfalls & Q&A

- **现象：watchdog abort 后的 core 里，互等线程的 bt 缺业务帧**。线程栈在 SIGABRT 时可能只保留顶部几帧（信号上下文限制）。
  解法：`thread apply all bt` 加大深度，或对关键锁直接读 __owner——锁记账不依赖栈回溯。
- **现象：__owner 读出的 LWP 与 info threads 对不上**。core 里 LWP 与编号（Thread N）是两套体系；owner 存的是内核 LWP。
  解法：用 info threads 的 `(LWP n)` 字段对账，不要用 Thread 编号。
- **现象：死锁"偶尔自动解开"**。trylock 或带超时的锁会让"死锁"退化为"长等待"。
  解法：出现自动解开就不要再 abort——分析等待时长的分布更有价值；真死锁的特征是超过任何合理时限都不动。

**Q1：为什么死锁不产生任何信号？** 信号需要事件触发（硬件异常/kill/定时器），而死锁是两个线程"合法地"阻塞在 futex 系统调用上——内核视角它们只是两个正常睡眠的线程。

没有异常就没有信号，没有信号就没有 core——直到外力（watchdog/人工）介入。

**Q2：`__owner` 字段是 glibc 承诺的接口吗？** 它在 `pthread_mutex_t` 的 `__data` 联合里，属 glibc 内部实现（文档标注为私有），

但 Linux 上 glibc 的 mutex 布局多年稳定，__owner 调试法是业内通用手段（业内也有基于同一字段的自动化脚本）。

生产代码不应读写它，取证用途可靠。

**Q3： watchdog 误报怎么办？** 关键路径如果合法耗时可能超过阈值（大查询/慢 IO），固定 5 秒会误拍。

解法：阈值按关键路径 P99 放大；或改为"进度计数器"模式——工作线程每次推进都喂狗，只有真停转才超时。

**Q4：两个线程互等是 AB-BA，三个线程呢？** 等待环同样闭合：T1 等 T2 持有的锁、T2 等 T3 的、T3 等 T1 的——断案方法完全一致（全景 bt 找各线程等的锁 + __owner 画环），只是环更长。

环检测工具（如 helgrind）做的正是这件事的自动化。
