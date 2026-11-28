# 29 · 终极悬案卷：12 案限时断案

> 全清单的毕业考试：12 个"事故现场"——只有**二进制 + core**（其中 2 案连符号都没有），源码全部遮蔽进 answers/。每案限时 25 分钟，产出四要素报告（崩溃函数 / 行号 / 根因 / 修复建议），对照答案卷核分。出题时每个现场都跑过"core 能否唯一指认根因"的自检断言链，歧义案不出卷。≥10/12 通关即毕业。

## Background

清单前 28 个项目都是"开着源码学手法"：README 告诉你崩溃类型，你验证取证路径。真实生产恰恰相反——只有 core，没人告诉你这是什么病。

把手法变成能力，中间隔着一次"无提示实战"：现场只有尸体（core）和凶器可能的指纹（地址帧），你要从信号类型、bt 形态、故障地址特征、stderr 遗言里自己定罪。这份悬案卷就是那道桥。

## What

12 案全部真实崩溃（SIGSEGV / SIGABRT，exit 139 / 134），覆盖清单两大阶段（C 崩溃与 C++ 崩溃）的各型病种；案号与业务包装如下——**崩溃类型故意不写**，这是考题：

| 案 | 业务现场 | 形态 |
|:--:|:---|:---|
| 01 | 传感器网关 telemetry_hub | 带符号 |
| 02 | INI 解析器 ini_parser | 带符号 |
| 03 | 日志轮转 log_rotate | 带符号 |
| 04 | 缓存驱逐 cache_evict | 带符号 |
| 05 | 事件总线 event_bus | 带符号 |
| 06 | 连接池 conn_pool | 🔒 无符号 |
| 07 | 配置热更 config_diff | 带符号 |
| 08 | 订单簿 order_book | 带符号 |
| 09 | 支付网关 pay_gateway | 🔒 无符号 |
| 10 | 精灵场景 sprite_scene | 带符号 |
| 11 | 爬虫池 crawler_pool | 带符号 |
| 12 | 转账账本 ledger_transfer | 带符号 |

断案流程一图：

![终极悬案卷断案流程：生成现场 → 勘查 core → 四要素报告 → 对照答案卷核分 → 错案复盘](images/cold_cases.svg)

上图怎么读：主路径是考生的五步——`./run.sh generate` 生成 12 现场（每案自检断言链把关）→ 领案限时勘查（gdb/addr2line/strings）→ 按 `reports/template.md` 写四要素报告 → 对照 `answers/` 核分 → 错案重走证据链。🔒 案多一步 addr2line/add-symbol-file 破译。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/29_cold_cases/images/cold_cases.html)
> （或本地打开 [`images/cold_cases.html`](images/cold_cases.html)）。

## When to Use

- 清单项目 4-28 全部做完后的毕业验收（本卷的前置）
- 面向生产的手感维护：隔段时间重跑一次，练"拿到陌生 core 第一小时做什么"
- 想检验自己能不能**只凭 core** 写出能交给同事的事故报告

什么时候不用：还没做完对应手法项目时（会变成翻答案盲猜）——按周计划走完 1-28 再来。

## Quick Start

前置：docker 与 gdb-lab:ubuntu24 镜像（见 docs/gdb-core-dump.md「环境配置」）。宿主机 `./run.sh generate`，脚本自动进容器。

**第一步：生成 12 案现场**（每案真实崩溃 + 自检，约 1 分钟）：

```text
=====> [generate] 12 案事故现场：编译 → 真实崩溃 → 收核 → 自检
  ✅ case_01：exit 139，core 落盘（telemetry_hub）
  ✅ case_02：exit 139，core 落盘（ini_parser）
  ...（12 案逐行；🔒 案多印"无符号案"标记）...
=====> [summary] 12 案就绪一览
| 案 | 二进制 | exit | 形态 |
| 06 | conn_pool | 134 | 🔒 无符号 |
  ✅ 全部自检通过 —— 每份 core 都能唯一指认根因
```

诚实预期：现场地址每次 generate 都随 ASLR 变化；报告里写**函数与行号**，不要写裸地址。case_12 含 3 秒 watchdog，generate 稍慢属正常。

**第二步：领案断案**（以 case_01 为例，限时 25 分钟）：

```bash
cd cases/case_01
gdb -q ./telemetry_hub core       # 开卷：bt / frame / print / x / info proc mappings
```

🔒 无符号案（06/09）现场多一个 `*.debug` 分离符号文件——破译三步：`addr2line -e <bin>.debug <PC>`、gdb 里 `add-symbol-file <bin>.debug <基址>`、`strings -t x core` 找运行期消息。

**第三步：写报告并核分**：按 [`reports/template.md`](reports/template.md) 写 `reports/case_NN.md`，四要素齐全后对照 `answers/case_NN.md` 核分（函数+行号 4 / 根因 3 / 修复 2 / 证据链 1）。**核分前别开 answers/**。

**第四步：错案复盘**：错在哪条证据、正确证据链是什么，写进报告末尾——复盘记入每日日志。

## How It Works

### 出题自检：core 能否唯一指认根因

`./run.sh generate` 对每案跑一条断言链（证据落 `answers/evidence/case_NN_*.txt`，与答案卷同属核分区，断案期间别看）：exit code 精确匹配（139/134）→ core 落盘 → gdb bt 里业务帧与案发行的模式断言（`answers/sources/case_NN/expected.sh` 声明）→ 🔒 案额外三关：现场 bt 不得出现源码行（strip 生效）、addr2line 按基址换算译出答案行、add-symbol-file 后符号 bt 恢复。任何一关失败即出卷失败——这就是"歧义案作废重出"的机械化版本。

### 难度梯度与案卷构成

3 案 C（01-03）练"故障地址定性 → 元数据回溯"的 C 基本功，8 案 C++（04-12）覆盖悬垂、所有权、异常链、并发四类生命周期病，其中 2 案（06/09）剥符号练生产破译。案号即大致难度序——但不保证，定罪靠证据不靠编号。

### 遮蔽机制

源码与答案卷从生成起就住在 `answers/`（`sources/case_NN/` 里每案一份 `expected.sh` 声明自检期望）；`cases/` 只有二进制、core、stderr 原文。重开卷用 `./run.sh clean && ./run.sh generate`，想看手法回退对应项目（01-28）的 README。

## Pitfalls & Q&A

- **现象：generate 后 core 里的地址与上次不同**。ASLR 正常行为。解法：报告与核分都锚定函数名与源码行号，地址只作过程证据。
- **现象：🔒 案 bt 全是 `?? ()` 与裸地址，无从下手**。这正是考点。解法：先 `info proc mappings` 认二进制基址，用 .debug 文件 addr2line/add-symbol-file（详见 26 号项目的完整手法）；libstdc++/libc 的帧名来自动态符号表，strip 不影响它们——帧链仍可读。
- **现象：报告写对了函数，根因定性错（如把悬垂说成越界）**。根因 3 分丢一半起步。解法：定性前先取证"指向的内存发生了什么"（mappings 对账 / x 看内容 / strings 找运行期副本），别从现象倒推。
- **现象：case_12 断案时 core 里找不到互等关系**。死锁案要看**所有线程**而不是崩溃线程。解法：`thread apply all bt` + `pthread_mutex_t.__data.__owner` 指认锁持有者 LWP（24 号项目手法）。

**Q1：每案 25 分钟超了怎么办？** 停笔按当前报告计分；报告不完整的案最高 4 分（只拿到定位分）。连续 3 案超时说明对应手法项目要回炉，别硬刷。

**Q2：core 能"唯一指认根因"是怎么保证的？** 每案的 expected.sh 断言链在生成时验证过：证据可达（bt/取证命令有确定输出）且证据指向唯一根因。你若发现某案能自圆其说两个根因，那是出题事故——记录下来，此案免计分。

**Q3：可以用 ASan/valgrind 辅助断案吗？** 不可以——现场只有二进制与 core，对应生产现实（事后拿到的东西只有这些）。工具类手法（cpp.md 线）是"预防"，本卷考"尸检"。

**Q4：想重考某一案怎么办？** `./run.sh clean && ./run.sh generate` 全部重生成（ASLR 后地址全变，但案情与行号不变）；answers/sources/ 保留源码，`unseal` 不需要——核分后源码本来就该对照着复盘。
