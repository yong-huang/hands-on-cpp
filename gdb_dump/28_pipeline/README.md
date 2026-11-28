# 22 · 自动断案流水线：collect.sh 批量出事故报告

> 项目 3-21 逐个手动断案练了手法，本实验把手法固化成脚本：collect.sh 遍历 crashes/ 下的全部崩溃程序，自动编译→收核→gdb -batch 提取四要素→生成 markdown 报告→完整性断言。一条命令对 5 个崩溃程序出 5 份报告——这就是 CI 集成的雏形。

## Background

前 20 个实验的断案全是手动逐个做：编译、跑、等崩、开 gdb、bt、记录——每案 10 分钟起步。5 个案子 50 分钟，50 个案子一天就没了。

自动化断案的关键是 gdb -batch（无人值守模式，项目 3 详细讲过）：把手动会话的命令序列化进 -ex 参数，一次执行后自动退出。把"编译→跑→提取→报告"四步串成脚本，CI 就能批量处理全部崩溃程序。

本实验的流水线还有内置质检：每个报告的四要素缺项即 die——脚本自身就是断言器，CI 只看退出码。

## What

collect.sh 流水线的四阶段：

| 阶段 | 动作 | 产出 |
|:---|:---|:---|
| build | 遍历 crashes/*.c/*.cpp → gcc/g++ -g -O0 编译 | build/<name> 二进制 |
| collect | ulimit -c unlimited → 逐个运行 → core 重命名归档 | build/core.<name> |
| analyze | gdb -batch 提取信号/函数/行/变量 → markdown | reports/<name>.md |
| assert | 每份报告四要素 grep 断言 | 缺项即 die |

可以把流水线想成"法证科的批量检测线"：每个检材（崩溃程序）走完标准化流程出报告。但和流水线不同的是，它内置了质检断言——报告缺项不只是标记 warning，而是脚本 exit 非 0，CI 直接 red。

五个检材里故意混了一个"不崩的程序"（silent）：流水线对它输出 N/A 而不报错——不崩是合法状态，不能因为"没崩"就 fail。

流水线的四阶段全景：

![collect.sh 流水线：编译 → 收核 → gdb 批处理 → 报告断言](images/pipeline.svg)

上图怎么读：主路径从 crashes/ 目录出发——编译全部源码 → ulimit 运行收核（core.<name> 归档）→ gdb -batch 提取四要素 → 完整性断言 → reports/*.md 输出。rose 卡片是 CI 集成要点。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/28_pipeline/images/pipeline.html)
> （或本地打开 [`images/pipeline.html`](images/pipeline.html)）。

## When to Use

三件事发生时，collect.sh 直接用：

- 回归测试新代码——把历史崩溃程序全部放进 crashes/，每次提交跑一遍流水线
- 生产 core 批量到货——dump 出来的 core 替换 build/core.<name>，流水线直接出报告
- 团队新成员培训——报告即教案，每份 md 就是一个案例

什么时候不需要：只有一两个崩溃要查（手动 gdb 更灵活）；需要交互式探查（-batch 只读不交互）。

| 手法 | 批量能力 | 灵活性 |
|:---|:---|:---|
| 手动 gdb | 1 案 10 分钟 | 最高（随时改问法） |
| collect.sh | 5 案 30 秒 | 固定（四要素模板） |
| CI 集成（本项目+CI） | 全量回归 | 断言驱动 |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪。crashes/ 下已有 5 个崩溃程序（null_deref/oob_write/stack_overflow/uaf/silent）。宿主机执行 `./collect.sh`（脚本自动进容器）。

**一条命令批量断案**：

```text
=====> [build] 编译 crashes/ 下的全部 .c/.cpp
  ✅ build/null_deref
  ✅ build/oob_write
  ✅ build/silent
  ✅ build/stack_overflow
  ✅ build/uaf

=====> [collect] 逐个运行，收核（core 文件落 build/core.<name>）
  ✅ null_deref：core 收到（272K）
  ⚠️  silent：无 core（可能是不产 core 的特殊情形）
  ✅ stack_overflow：core 收到（8.2M）

=====> [analyze] gdb -batch 逐个提取四要素 → markdown 报告
  ✅ reports/null_deref.md
  ✅ reports/oob_write.md

=====> [assert] 报告四要素完整性检查（缺项报错 = CI 断言）
  ✅ 全部报告四要素齐全
  ⚠️  报告数：5 —— 详见 reports/
```

诚实预期：uaf 的 core 可能收不到（glibc 2.39 的 safe-linking 使 UAF 写有时不崩），流水线对它输出 N/A 而不报错——这正是"有 core 却 N/A 才是 bug"的断言设计的价值。

silent 程序正常退出，同样 N/A——不崩是合法状态。bash 的 Segmentation fault/Aborted 播报行属于正常现场。

## How It Works

### 手动断案：流水线的核心命令分解

collect.sh 的 analyze 阶段对每个 core 执行一条 gdb -batch 命令链——分解如下（以 null_deref 为例）：

```bash
gdb -q -batch \
    -ex 'p $_siginfo.si_signo' \
    -ex 'bt 3' \
    -ex 'info locals' \
    build/null_deref build/core.null_deref
```

三个 -ex 对应四要素中的三个（信号 / 崩溃函数+行 / 关键变量），bt 3 兼取崩点与调用方。

gdb -batch 的退出码恒为 0（除非 gdb 自身出错），所以报告质量要靠**报告内容 grep 断言**保证——assert 阶段做的是这件事。

### 断言的粒度：什么算"缺项"

assert 阶段检查每个报告里四个 section 标题存在——缺任何标题即 die。但"标题存在"不等于"内容正确"：`## 信号` 下写了 `N/A（无 core）` 也算有标题。

所以第二条断言是：**有 core 文件却报 N/A = 提取失败**（core 存在但 gdb 没提取出信号，说明 gdb -batch 命令链有 bug）。

这个两级断言的设计：宽松到不崩的程序能过、严到有 core 提取失败必报错。

CI 集成的断言粒度就在这两条线之间。

### CI 集成的最小改动

把 collect.sh 塞进 CI 只需三行：

```yaml
- run: ./collect.sh crashes/ reports/
# collect.sh 退出码非 0 = 断案失败 = CI red
- run: grep -q "N/A" reports/*.md && echo "::warning::部分程序无 core"
# 可选：N/A 做软告警
```

生产上的扩展方向：把 reports/ 挂到 artifact 存储、对 __owner 做跨运行对账（项目 19 的等待环检测自动化）、崩溃频率趋势图。

全部建立在"流水线产出结构化报告"这个基座上。

## Pitfalls & Q&A

- **现象：core 文件收了但 gdb -batch 报 "No such file"**。core 落在进程 cwd（即运行时的目录），但脚本在 build/ 外面找。解法：`(cd build && ./binary)` 让 cwd 与 core 落点一致，再从 build/ 取 core。
- **现象：不同程序的 core 互相覆盖**。裸 core_pattern=core 下所有程序的 core 都叫 "core"。解法：每个程序在自己的子目录运行（本项目 3 的做法）或用 core_pattern 的 %e.%p 占位符（项目 2 的做法）。
- **现象：流水线对"不崩的程序"也报错**。silent 程序正常退出是合法的——流水线对它报 N/A 不 die。解法：区分"有 core 但提取失败"（die）与"没 core"（N/A，通过）——assert 阶段已内置。

**Q1：为什么用 `-ex 'p $_siginfo.si_signo'` 而不是 `-ex 'info program'`？** si_signo 给出的是精确数值（11 = SIGSEGV），可直接 grep 断言。

info program 的文本格式跨 gdb 版本不稳定。CI 断言要求"字段化输出"，不走人类可读路线。

**Q2：报告格式为什么选 markdown 而不是 JSON？** markdown 让人直接阅读（报告即教案），grep 也能断言结构（查 section 标题）。生产上可加一行 jq 转换——底座是"流水线产出的每份报告结构一致"，格式变体不影响基座。

**Q3：crashes/ 里的程序有编译警告怎么办？** -Wall/-Wextra 的警告不影响流水线运行——警告是给开发者看的，流水线只关心"能不能编译出二进制"和"崩了之后能不能提取"。-Werror 可选加但不是默认。

**Q4：怎么把新崩溃案例加入流水线？** 把崩溃的 .c/.cpp 放进 crashes/ 目录，重跑 `./collect.sh` 即可——编译、运行、提取、断言全自动。本案的设计目标就是"加案零成本"。
