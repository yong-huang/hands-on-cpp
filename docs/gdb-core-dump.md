# 💥 gdb 分析 core dump 29 小项目学习清单 · Todo List

> 通过 29 个小项目拿下 core dump 调试：每个项目都**先制造真实崩溃**（程序真的 SIGSEGV/SIGABRT、真的生成 core 文件），再用 gdb 从 core 里把根因挖出来——不模拟、不看图说话
> 本机可跑：OrbStack + Docker Ubuntu 24.04 容器（`gdb-lab:ubuntu24` 镜像已构建：gcc 13.3.0 / gdb 15.1 / valgrind 3.22，国内源，2026-11-11 E2E 实测：崩溃 → core → gdb bt 精确定位崩溃行）；进阶 2 项目用 Lima VM（systemd-coredump 生产流）
> 为什么不用 macOS 本机：宿主机无 gdb（仅 lldb）且 core 机制不同；容器内流程与真实 Linux 服务器完全一致，core dump 是 Linux 工作流，学就学真的
> 知识体系型：阶段即能力等级——从「会开门」（崩出第一个 core）到「上生产」（无符号 core、自动断案流水线），终极项目为 12 案限时断案的悬案卷
> **2026-11-28 C++ 扩充**：应"重点学 C++ 的 core dump"扩充 6 个 C++ 项目并整体重排（17-20 进阶 C++ 单线程、22 C++ 线程、27 C++ 符号工具）；原 17-22 顺移为新 21-26/28，映射见下表——旧编号的踩坑笔记/日志对应换算即可
> 动手产物放 `gdb_dump/NN_短名/`（与 `core/` 平级的独立实验树——`core/` 是 cpp.md 的核心概念实验目录，名字与 core dump 文件撞车，gdb 线不混进去），每项目一个独立目录
> 篇幅预算（沿用 cpp.md 拍板）：实验 README 适当超过 150 行没关系——优先保证例子与解释完整，不为凑行数删内容
> 预计周期：8 周（每天 1-1.5 小时）

## 🤖 AI 辅助提示词速查

| 场景 | 提示词 |
|:---|:---|
| **开始一个新项目** | `我要开始 gdb 断案清单项目「[名称]」（docs/gdb-core-dump.md 项目 N）。请在 gdb_dump/NN_短名/ 给我完整代码约 [行数] 行：一个必然真实崩溃的 C/C++ 程序（g++ -g -O0 -pthread 按需）+ 生成 core 的运行脚本（ulimit -c unlimited，容器内跑）+ gdb 断案步骤 README。崩溃类型：[项目信息表要点]。附三步验收命令（崩溃 exit code / core 文件存在 / gdb bt 定位输出）。只输出代码与脚本。` |
| **排障** | `gdb_dump/NN 项目里 [现象]，报错：[粘贴]。环境：OrbStack 容器 gdb-lab:ubuntu24（Ubuntu 24.04 arm64，gcc 13.3，gdb 15.1）。请分析根因并给最小修复。` |
| **断案模拟（本清单特色）** | `给我一个"事故现场"：只提供二进制（可 strip）和 core 文件路径，隐藏源码提示。我用 gdb 断案，输出四要素报告（崩溃函数/行号/根因/修复建议），你按法医标准逐条评分纠偏。` |
| **面试官追问模拟** | `我完成了项目 N（gdb_dump/NN）。请扮演资深 C++ 面试官，针对「core dump 调试」连续追问 5 个递进问题（现象 → 内核/glibc/运行时机制 → 变体陷阱），我逐个作答后给评分与纠偏。` |

## 📊 总进度

进度：░░░░░░░░░░░░░░░░░░░░ 22/29 (76%)

| 阶段 | 项目数 | 已完成 |
|:---|:---:|:---:|
| 第一阶段：地基 —— 让程序崩出 core 并看懂它（1-3） | 3 | 3 |
| 第二阶段：基础 C 崩溃图鉴（4-8） | 5 | 5 |
| 第三阶段：堆内存崩溃深水区（9-12） | 4 | 4 |
| 第四阶段：C++ 特有崩溃（13-20） | 8 | 4 |
| 第五阶段：多线程与信号崩溃（21-24） | 4 | 3 |
| 第六阶段：生产化实战（25-28） | 4 | 3 |
| 终极：悬案卷限时断案（29） | 1 | 0 |
| **合计** | **29** | **22** |

## 🔀 2026-11-28 编号映射（旧 → 新）

> 已完成项目的目录整体重排（不挖号、只整体重排），旧笔记按此表换算编号

| 旧 | 新 | 项目 | 说明 |
|:---:|:---:|:---|:---|
| 1-16 | 1-16 | 不变 | 地基 / C 崩溃 / 堆 / C++ 基础四类 |
| 17_mt_crash | **21**_mt_crash | 多线程崩溃定位 | 让位给 C++ 进阶四连 |
| 18_sig_handler | **23**_sig_handler | 信号处理内崩溃 | 排在 C++ 线程案之后 |
| 19_deadlock_abort | **24**_deadlock_abort | 死锁 abort | 同上 |
| 20_coredumpctl | **25**_coredumpctl | systemd core 管家 | 生产化段后移 |
| 21_no_symbols | **26**_no_symbols | 无符号断案 | C++ 符号案（27）以它为前置 |
| 22_pipeline | **28**_pipeline | 自动断案流水线 | 依旧在悬案卷前 |
| （新增） | **17-20 / 22 / 27** | C++ 进阶 ×6 | 见各项目节 |
| 23（计划） | **29** | 终极悬案卷 | 案卷构成随 C++ 扩充更新 |

---

## 🗂️ 第一阶段：地基 —— 让程序崩出 core 并看懂它（项目 1-3）

> **目标**：理解 core dump 从内核到磁盘的完整链路，掌握 gdb 分析 core 的核心命令，拿到任何 core 都能第一眼看清崩溃现场

### [ ] 项目 1：环境点火 —— 第一次真实 core dump

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~60 行（crash.c + run.sh + README） |
| **核心知识点** | ulimit -c、core_pattern、SIGSEGV、gdb 三板斧（bt / frame / print） |
| **技术栈** | gdb-lab:ubuntu24 容器（✅ 已实测就绪）、gcc -g -O0 |
| **验收标准** | ① `./run.sh` 后程序 exit 139（SIGSEGV）且目录出现 core 文件（>0 字节）；② `gdb -q -batch -ex bt ./crash ./core` 输出含 `#0 do_write` 与 `crash.c:5`；③ 口答 core 没生成的 5 个常见原因（ulimit 为 0 / 路径不存在 / 磁盘满 / 被 handler 接管 / 无写权限） |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「环境点火」（docs/gdb-core-dump.md 项目 1）。请在 gdb_dump/01_first_core/ 给我 ~60 行：一个空指针解引用崩溃的 C 程序（-g -O0）+ run.sh（容器内 ulimit -c unlimited 编译运行并确认 core 生成）+ README 写清"为什么会有 core / core 里有什么 / gdb 怎么打开"。附三步验收命令。只输出代码与脚本。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 2：core dump 机制解剖 —— 内核如何把进程尸体写成文件

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~120 行（演示程序 ×3 + 实验脚本 + 笔记） |
| **核心知识点** | core_pattern 占位符（%e %p %s %t）、管道模式 `\|/usr/bin/handler`、apport/systemd-coredump 为何"吞 core"、ELF core 的 PT_NOTE（NT_PRSTATUS 寄存器快照） |
| **前置** | 项目 1 |
| **验收标准** | ① 设 `kernel.core_pattern=/work/cores/core.%e.%p` 后崩溃生成带程序名+PID 的 core 文件；② `file core` 输出含被终止信号名；③ `readelf -n core` 能看到 NT_PRSTATUS notes 并指出通用寄存器快照在哪；④ 笔记说清"生产服务器 core 常见消失的 3 个原因" |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「core dump 机制解剖」（docs/gdb-core-dump.md 项目 2）。前置项目 1 已完成。请在 gdb_dump/02_core_mechanism/ 给我 ~120 行 + 脚本：演示 core_pattern 占位符（%e.%p.%s.%t）、用 cat 脚本当管道 handler 演示 "\|handler" 模式、readelf -n 解剖 core 文件的 PT_NOTE 段。README 讲清内核 do_coredump → core_pattern → 文件/管道 的链路与 apport/systemd-coredump 吞 core 现象。附验收命令。只输出代码与脚本。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 3：gdb 命令体系 —— 分析 core 的六大类命令

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~80 行（3 个不同崩溃的 demo + cheatsheet.md） |
| **核心知识点** | bt/bt full、frame/up/down、info args/locals/registers、print、x 命令、list、info symbol、-batch 无人值守分析 |
| **前置** | 项目 1 |
| **验收标准** | ① 对 3 个不同崩溃的 core，各用一条 `gdb -q -batch -ex ...` 命令链提取：信号类型 / 崩溃函数 / 源码行 / 关键变量值，4 项全对；② cheatsheet.md 收录 ≥15 条命令并各配一行"什么时候用"；③ 不开 README 只凭 cheatsheet 复现断案流程 |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「gdb 命令体系」（docs/gdb-core-dump.md 项目 3）。请在 gdb_dump/03_gdb_basics/ 给我 ~80 行 + cheatsheet.md：3 个不同崩溃的小程序（空指针/栈溢出/未初始化变量）各生成一份 core，每份配一条 gdb -batch 命令链断案；cheatsheet 按"看调用栈/看数据/看寄存器/看源码/看符号/无人值守"六类收录 ≥15 条命令。附验收命令。只输出代码与文档。`

**完成日期**：________
**踩坑记录**：________

---

## 🗂️ 第二阶段：基础 C 崩溃图鉴（项目 4-8）

> **目标**：拿到指针类崩溃的 core 能一眼定性——从故障地址、寄存器、栈帧形态读出崩溃种类，建立"崩溃现场解剖学"直觉

### [ ] 项目 4：空指针与 NULL 偏移 —— 识别"地址很小"的崩溃

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~90 行（p=NULL 直接解引用 + p=NULL 后按偏移访问结构体成员两种） |
| **核心知识点** | 故障地址特征（0x0 / 0x8 / 0x18…小地址）、si_addr、从 `$pc` 与故障地址反推 NULL+offset、SIGSEGV SEGV_MAPERR |
| **前置** | 项目 3 |
| **验收标准** | ① 两个 core 均 bt 定位到崩溃行；② 对偏移版 core，报告里从崩溃地址（如 0x10）推断出"NULL 基址 + 结构体偏移 16"并指出对应成员；③ 用 `p $_siginfo._sifields._sigfault.si_addr` 打印出故障地址 |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「空指针与 NULL 偏移」（docs/gdb-core-dump.md 项目 4）。请在 gdb_dump/04_null_deref/ 给我 ~90 行：①直接 NULL 解引用 ②NULL 指针 + 结构体成员偏移访问（如 p->score），各自真实崩溃生成 core；README 教从崩溃地址大小定性 NULL 系崩溃、用 $_siginfo 查 si_addr。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 5：野指针与未初始化指针 —— 地址不合法的两种死法

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~90 行（未初始化指针 + free 后未置 NULL 的悬垂指针各一） |
| **核心知识点** | 野指针值随机性、info proc mappings 判断地址归属、SIGSEGV SEGV_ACCERR 与 MAPERR 区别、悬垂指针 |
| **前置** | 项目 4 |
| **验收标准** | ① 两个 core bt 定位崩溃行；② 用 `info proc mappings` 证明野指针崩溃地址不在任何映射区间内（报告引用输出）；③ 口答"野指针 vs NULL 指针在 core 里的地址特征差异" |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「野指针与未初始化指针」（docs/gdb-core-dump.md 项目 5）。请在 gdb_dump/05_wild_ptr/ 给我 ~90 行：①未初始化指针解引用 ②free 后悬垂指针再使用，各自真实崩溃生成 core；README 教用 info proc mappings / info files 判断崩溃地址合法性，以及"野指针地址为何看起来像合法地址"。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 6：栈溢出 —— 无限递归的千层坟场

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~70 行（无限递归 + 带参数的递归各一） |
| **核心知识点** | 栈空间限制（ulimit -s）、递归与栈帧、bt 千层帧、`bt N` 限深、栈指针逼近栈底特征 |
| **前置** | 项目 3 |
| **验收标准** | ① core 的 bt 显示 ≥100 层同名递归帧（用 `bt 30` 截断展示，报告说明完整深度）；② `ulimit -s 1024` 与默认 8192 各跑一次，两份 core 的递归深度不同（数值写进报告）；③ 说清为什么栈溢出崩溃点总在"最深那帧" |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「栈溢出」（docs/gdb-core-dump.md 项目 6）。请在 gdb_dump/06_stack_overflow/ 给我 ~70 行：无限递归程序（递归函数带参数以便各帧可辨），真实栈溢出崩溃生成 core；README 教 bt 限深查看递归链、对比 ulimit -s 1024/8192 两种栈大小的崩溃深度、识别"栈溢出型 SIGSEGV"的地址特征（逼近 sp）。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 7：数组越界读写 —— 第一次见识"崩溃点 ≠ 案发现场"

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~110 行（栈数组 off-by-one 覆盖相邻变量 + 越界写坏返回地址导致崩溃在别的函数） |
| **核心知识点** | off-by-one、栈帧布局（局部变量相邻排列）、崩溃点与出错点分离、"先查被改坏的值是谁写的" |
| **前置** | 项目 6 |
| **验收标准** | ① case A：bt 定位越界访问行，且在 core 里 print 出被越界改写的相邻变量"脏值"；② case B：崩溃出现在非肇事函数，报告通过追踪被踩坏的返回地址/指针找到真正案发行；③ 报告明确写出"崩溃点 vs 案发现场"两层结论 |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「数组越界读写」（docs/gdb-core-dump.md 项目 7）。请在 gdb_dump/07_overflow_write/ 给我 ~110 行：①栈数组 off-by-one 写坏相邻局部变量（轻症，先观察脏值再崩）②越界写覆盖返回地址/指针导致崩溃发生在完全另一个函数（重症）。README 讲"崩溃点≠案发现场"的追踪方法。两个程序都真实崩溃生成 core。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 8：只读段与非法指令 —— SIGSEGV 之外的崩溃信号

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~90 行（写字符串字面量 .rodata + 函数指针野跳转各一） |
| **核心知识点** | .rodata 只读段映射（SEGV_ACCERR）、SIGILL vs SIGSEGV、info symbol $pc、跳转到垃圾地址的 bt 形态 |
| **前置** | 项目 5 |
| **验收标准** | ① 两个 core 的 signal 分别为 SIGSEGV 与 SIGILL（`info program` / batch 输出为证）；② 写 .rodata 版：`info symbol $pc` 输出指向 .rodata 区间；③ 野跳版：bt #0 是无名地址帧（`?? ()`），报告用 `disassemble` 反推调用点；④ 口答 SIGILL(4)/SIGSEGV(11)/SIGBUS(7) 三者典型成因 |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「只读段与非法指令」（docs/gdb-core-dump.md 项目 8）。请在 gdb_dump/08_rodata_sigill/ 给我 ~90 行：①向字符串字面量写入触发 SIGSEGV（.rodata 只读页）②把垃圾值当函数指针调用触发 SIGILL/异常跳转。各自真实崩溃生成 core；README 教区分 SIGSEGV/SIGILL/SIGBUS、用 info symbol 与 disassemble 从无名帧反推调用方。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

## 🗂️ 第三阶段：堆内存崩溃深水区（项目 9-12）

> **目标**：攻克最难的堆类崩溃——学会在"崩溃点不在案发现场"时反推出真凶，理解 glibc 堆的行为如何写进 core

### [ ] 项目 9：use-after-free —— 地址还"合法"，但内容已改朝换代

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~100 行（free 后读写堆块 + 释放后被新分配覆盖两种时序） |
| **核心知识点** | 悬垂堆指针、glibc tcache 复用、内存内容前后对比（x/16gx）、为什么 UAF "有时不崩"、ASan/valgrind 为何能更早抓住 |
| **前置** | 项目 5 |
| **验收标准** | ① core bt 定位到 UAF 访问行；② 报告含 free 前后同一地址的 `x/16gx` 输出对比，指出内容被 tcache 元数据/新分配覆盖的证据；③ 用 valgrind 跑同一程序，Invalid read 报告与 core 定位互相印证 |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「use-after-free」（docs/gdb-core-dump.md 项目 9）。请在 gdb_dump/09_use_after_free/ 给我 ~100 行：free 后继续读写堆块，一段时序下真实 SIGSEGV 生成 core；README 教在 gdb 里对比 free 前后堆块内容（x/16gx）、解释 tcache 复用为何让 UAF 时崩时不崩；脚本附 valgrind 对照运行。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 10：double free —— glibc 亲手按下 abort

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~90 行（double free 触发 tcache 检测 + free 野指针触发 invalid size 两种） |
| **核心知识点** | SIGABRT 与断言消息（"free(): double free detected in tcache 2"）、__libc_message → abort → raise 调用链、从 core 的 bt 读出 glibc 错误信息、fastbin/tcache key 机制 |
| **前置** | 项目 9 |
| **验收标准** | ① 程序被 SIGABRT 终止且生成 core（exit 134）；② core 的 bt 显示 `abort → __libc_message → free` 调用链并定位到二次 free 的业务代码行；③ stderr 的 glibc 错误消息与 bt 位置互相印证写进报告；④ 说清为什么 core 里能"复活"出被打印过的错误消息（消息是运行时打印的，core 只是定格） |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「double free」（docs/gdb-core-dump.md 项目 10）。请在 gdb_dump/10_double_free/ 给我 ~90 行：同一指针 free 两次触发 glibc "double free detected in tcache 2" abort（SIGABRT 真实生成 core）；README 教从 SIGABRT core 的 bt 里读出 abort 链与业务层肇事帧、glibc tcache key 检测原理。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 11：堆溢出破坏元数据 —— 崩溃在千里之外

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~120 行（strcpy 越界写坏相邻 chunk 头，崩溃在之后的 malloc/free） |
| **核心知识点** | malloc chunk 元数据（size 字段）、"malloc(): corrupted top size" 类 abort、崩溃点与出错点跨函数分离、排查思路（嫌疑写操作回溯） |
| **前置** | 项目 10 |
| **⚠️ 风险** | glibc 2.x 对堆破坏的检测点随版本演进，本清单锁定 glibc 2.39（镜像内置）；换 glibc 版本现象可能不同，报告里注明版本 |
| **验收标准** | ① 崩溃（SIGABRT）发生在与越界写入完全不同的函数，bt 为证；② 报告从崩溃点回溯定位到越界写入的肇事行（两层结论）；③ valgrind 同跑输出 Invalid write，与 gdb 结论一致；④ 口答"为什么堆溢出常常崩在完全不相关的地方" |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「堆溢出破坏元数据」（docs/gdb-core-dump.md 项目 11）。请在 gdb_dump/11_heap_overflow/ 给我 ~120 行：函数 A 里对堆缓冲区越界写坏相邻 chunk 元数据，崩溃发生在函数 B 的 malloc/free（glibc "corrupted size/top size" abort）——真实崩溃生成 core；README 教"从远处崩溃回溯真凶写点"的方法论 + valgrind 对照。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 12：内存耗尽与 OOM —— 有 core 和没 core 的两种死法

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~110 行（malloc 返回 NULL 后解引用 + 持续泄漏触发 cgroup OOM Kill） |
| **核心知识点** | malloc 失败返回 NULL（overcommit 现实）、cgroup/容器 OOM Killer、OOMKilled 状态、**为什么 OOM Kill 没有 core**、dmesg 佐证 |
| **前置** | 项目 9 |
| **验收标准** | ① case A：malloc 失败解引用 → SIGSEGV core，bt 定位 NULL 检查缺失行；② case B：容器 `--memory=100m` 下持续泄漏被内核杀，`docker inspect` 的 `.State.OOMKilled` 为 `true` 且**无 core 文件**；③ 报告说清两种死法的本质区别与 OOM Kill 无 core 的原因；④ 用 `docker logs` / dmesg 找到 OOM 证据行 |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「内存耗尽与 OOM」（docs/gdb-core-dump.md 项目 12）。请在 gdb_dump/12_oom/ 给我 ~110 行 + 脚本：①malloc 大内存失败返回 NULL 未检查→解引用真实崩溃出 core ②每秒泄漏数 MB、容器 --memory=100m 跑到被 OOM Kill（无 core）；README 讲 overcommit、OOM Killer 选杀逻辑、为什么 OOM Kill 不产生 core 以及生产上如何判别"core 缺失 = 被内核杀"。附两种死法的验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

## 🗂️ 第四阶段：C++ 特有崩溃（项目 13-20）

> **目标**：C++ 的 STL、异常、虚函数在 core 里长什么样——看得懂 libstdc++ 的帧，能在异常 abort 的 core 里挖出错误消息。前半程（13-16）打基础：容器越界、迭代器失效、未捕获异常、vptr 破坏；后半程（17-20）进阶：引用语义悬垂、闭包生命周期、智能指针误用、noexcept 与栈展开——这四类是 C++ 代码 review 里最高频的崩溃来源

### [ ] 项目 13：vector operator[] 越界 —— release 不检查，debug 抓现行

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~90 行（同一越界代码的两个编译版本对照） |
| **核心知识点** | operator[] 无边界检查 vs .at() 抛异常、_GLIBCXX_ASSERTIONS、同源码不同编译开关的崩溃差异、std::out_of_range 终止输出 |
| **前置** | 项目 7 |
| **验收标准** | ① release 版：越界访问真实 SIGSEGV（或静默改写后崩溃）生成 core，bt 定位到 `[]` 行；② `-D_GLIBCXX_ASSERTIONS` 版：直接终止并打印出越界断言消息（含越界下标值），报错行与 release 崩溃行相同；③ 报告写清两个版本行为差异的机制原因 |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「vector 越界」（docs/gdb-core-dump.md 项目 13）。请在 gdb_dump/13_vector_oob/ 给我 ~90 行：同一份 vector 越界代码编译两版——release（-O2 真实崩溃出 core）与 -D_GLIBCXX_ASSERTIONS（越界即终止打印断言消息）；README 讲 operator[]/at/_GLIBCXX_ASSERTIONS 三档检查差异与"debug 能跑 release 崩"的经典现象。附两版各自的验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 14：迭代器失效 —— bt 里穿过去 libstdc++ 的帧找到自己的锅

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~100 行（erase 后继续用旧迭代器 + push_back 扩容后旧引用/迭代器越界访问） |
| **核心知识点** | 迭代器失效规则、扩容搬移、core 里迭代器=裸指针、辨认 libstdc++ 内部帧并向上跳回业务帧 |
| **前置** | 项目 13 |
| **验收标准** | ① 两个 core 均 SIGSEGV 且 bt 深入 libstdc++ 内部帧；② 报告演示 `frame N` 从 STL 内部帧逐层 up 回到自己代码的调用行，定位到"使用了失效迭代器"的语句；③ 口答 vector erase/push_back/insert 各自的失效规则 |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「迭代器失效」（docs/gdb-core-dump.md 项目 14）。请在 gdb_dump/14_iter_invalidate/ 给我 ~100 行：①erase 后继续使用保存下来的旧迭代器 ②push_back 扩容后使用旧迭代器/引用——各自真实 SIGSEGV 生成 core，bt 能看到 libstdc++ 内部帧；README 教"穿过 STL 帧"定位业务肇事行的方法与失效规则速查表。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 15：未捕获异常 —— SIGABRT core 里的"遗言"挖掘

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~90 行（throw 自定义异常未捕获 + throw 字符串字面量两种） |
| **核心知识点** | std::terminate → abort 链、__cxa_throw/__gxx_personality、在 core 里 print 出异常对象的 what() 消息、异常帧回溯 |
| **前置** | 项目 10 |
| **验收标准** | ① SIGABRT 生成 core，bt 显示 terminate/abort 链并回溯到 throw 语句所在业务行；② 在 core 里成功 print 出异常消息字符串（内容与 throw 的完全一致，命令写进报告）；③ 口答"未捕获异常的 core 为什么常常看不到 throw 的帧"及补救（catch 块外层 + bt 的 unwind 限制） |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「未捕获异常」（docs/gdb-core-dump.md 项目 15）。请在 gdb_dump/15_uncaught_exc/ 给我 ~90 行：throw 自定义异常类（带消息字符串）无人捕获 → std::terminate → abort 真实生成 SIGABRT core；README 教从 bt 回溯到 throw 点、在 core 里恢复并 print 异常对象的 what() 消息（挖掘"遗言"）。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 16：vptr 被破坏 —— 跳进垃圾地址的崩溃

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~110 行（越界写坏对象头部 vptr + 析构后调用虚函数两种） |
| **核心知识点** | 虚表指针 vptr、间接调用跳转垃圾地址（SIGSEGV IADDR）、bt #0 无名帧、x/4gx 查看对象头、从调用点反推对象被谁破坏 |
| **前置** | 项目 14 |
| **验收标准** | ① 两个 core 的 bt #0 均为无名地址帧（`0x??? in ?? ()`）；② 报告用 `x/1gx this` 展示 this 指向对象的 vptr 已不是合法 vtable 地址（与正常对象对照）；③ 通过向上回溯帧定位到破坏 vptr 的越界写行 / 已析构对象的调用行；④ `disassemble` 展示崩溃 PC 落在垃圾地址的间接跳转证据 |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「vptr 被破坏」（docs/gdb-core-dump.md 项目 16）。请在 gdb_dump/16_vptr_corrupt/ 给我 ~110 行：①相邻缓冲区越界写坏多态对象的 vptr，调用虚函数时跳进垃圾地址 ②delete 后再调虚函数——各自真实 SIGSEGV 生成 core，bt #0 为无名帧；README 教对比正常/损坏对象的 vptr、从无名帧反推间接调用点。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 17：string_view 悬垂 —— 引用语义的视图，指向已释放的堆

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~100 行（① 绑定临时 string 后继续使用 ② 绑定 vector\<string\> 元素、erase/clear 该元素后继续使用两种；对照实验：push_back 扩容搬移**不**释放 string 堆缓冲、不悬垂不崩） |
| **核心知识点** | string_view 不持有内存（只存 ptr+len 二元组）、临时对象与容器元素的生命周期规则、"哪种容器操作真的会悬垂"（元素析构才释放数据，扩容搬移只移指针）、大 string 走 mmap 分配使悬垂"必崩"（对照项目 9 的时崩时不崩）、x/1gx 读视图二元组、strings 在 core 里找回"内容曾存在"的运行期副本 |
| **前置** | 项目 9、13 |
| **验收标准** | ① 两个 core 均 SIGSEGV，bt 定位到 string_view 的使用行；② `x/1gx`（或 p sv 的成员）读出视图的 (ptr, len) 二元组，ptr 经 `info proc mappings` 证明已不在任何映射区间（与项目 5 的对账手法呼应）；③ `strings -t x core` 能找到字符串内容的运行期副本（证明数据真实存在过、随后被释放——"悬垂≠没指向过"）；④ 对照实验记录：扩容搬移版不崩的原因（string 对象浅拷贝、堆缓冲不动）；口答 string_view 与 const string& 各自的悬垂场景差异（函数返回 string_view、临时绑定、容器元素析构） |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「string_view 悬垂」（docs/gdb-core-dump.md 项目 17）。请在 gdb_dump/17_string_view_dangle/ 给我 ~100 行：①string_view 绑定函数返回的临时 string 后继续使用 ②string_view 指向 vector<string> 元素、push_back 扩容搬移后继续使用——大 string（如 256KB，走 mmap）保证悬垂必崩，各自真实 SIGSEGV 生成 core；README 教 x/1gx 读视图 (ptr,len) 二元组、info proc mappings 对账悬垂地址、strings 找回运行期副本，并对照项目 9 的 UAF 讲"C++ 引用语义类型"的悬垂规律。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 18：lambda 捕获悬垂 —— 闭包比被捕获者活得久

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~110 行（① 按引用捕获大对象、作用域退出后延迟调用 ② 调用空的 std::function 触发 bad_function_call 两种） |
| **核心知识点** | [&] 全按引用的陷阱、闭包对象 vs 被捕获对象两个生命周期、std::function 的 _M_invoke 帧在 bt 里的样子、std::bad_function_call → terminate 链、回调注册/延迟执行模式（生产服务定时器、observer） |
| **前置** | 项目 15、17 |
| **验收标准** | ① case A 真实 SIGSEGV 生成 core：bt 从 std::function 的 _M_invoke 模板帧回溯到业务调用行，报告穿过模板帧定位悬垂引用；② core 里 print 被悬垂引用的变量（脏值或指向已释放堆），info proc mappings 对账；③ case B SIGABRT 生成 core：stderr 横幅含 bad_function_call，bt 回溯到空 function 的调用行（与项目 15 的 terminate 链对照）；④ 口答值捕获 vs 引用捕获在 core 里的取证差异（值捕获的数据在闭包对象成员里，引用捕获只有一层间接） |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「lambda 捕获悬垂」（docs/gdb-core-dump.md 项目 18）。请在 gdb_dump/18_lambda_dangle/ 给我 ~110 行：①lambda 按引用捕获大对象（vector，≥1MB 走 mmap），存入 std::function 后其作用域退出，延迟调用时真实 SIGSEGV 生成 core（bt 经 _M_invoke 帧）②调用空 std::function 抛 std::bad_function_call 未捕获 → terminate → SIGABRT core；README 教读闭包的取证姿势（值捕获在闭包成员、引用捕获一层间接）、bad_function_call 与项目 15 未捕获异常链的异同、生产回调注册模式的防悬垂手段。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 19：智能指针误用 —— 所有权误解的两种死法

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~110 行（① release() 之后又 delete 裸指针 → double delete ② get() 出的裸指针在 reset 后继续使用两种） |
| **核心知识点** | release/get/reset 三兄弟语义、double delete 的 bt 里 operator delete 帧（对照项目 10 的 free 链）、libstdc++ 的 operator delete(void*, size_t)（sized deallocation）、控制块与引用计数、裸指针逃逸（get() 的边界） |
| **前置** | 项目 10、16 |
| **验收标准** | ① case A SIGABRT 生成 core：bt 显示 `abort → operator delete → 业务行` 帧链（与项目 10 的 free 链逐帧对照写进报告）；② case B SIGSEGV 生成 core：bt 定位到裸指针使用行，`x/16gx` 显示堆内容已被 tcache 元数据覆盖（呼应项目 9）；③ 报告列出 bt 里识别"C++ 崩溃"的特征帧（operator new/delete、_M_invoke、__cxa_*）；④ 口答 release 与 reset 的语义差别、为什么"release 后再 delete"是双重释放 |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「智能指针误用」（docs/gdb-core-dump.md 项目 19）。请在 gdb_dump/19_smart_ptr_crash/ 给我 ~110 行：①unique_ptr.release() 接管裸指针后又手动 delete，且 unique_ptr 析构再 delete 一次 → double delete 触发 glibc abort（SIGABRT core，bt 有 operator delete 帧）②shared_ptr.get() 的裸指针存下来后 reset，继续用裸指针 → 真实 SIGSEGV 生成 core（x/16gx 看 tcache 覆盖）；README 教对照项目 10 的 C 版 double free 读帧链差异、operator new/delete 特征帧识别、get() 裸指针逃逸的边界规则。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 20：noexcept 与栈展开 —— terminate 的另外两个入口

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~110 行（① noexcept 函数内抛异常 → terminate ② 栈展开期间析构函数再抛异常 → terminate 两种） |
| **核心知识点** | noexcept 的运行时语义（违反不是 UB 而是直达 terminate）、栈展开（stack unwinding）两阶段协议、析构函数默认 noexcept、双重异常现场在 bt 里的形态、与项目 15 未捕获异常链的差异（本项目栈帧完整保留） |
| **前置** | 项目 15 |
| **验收标准** | ① 两个 SIGABRT core 的 bt 均含 terminate 链且业务帧完整（栈未展开的证据写进报告）；② case A bt 显示 noexcept 函数帧紧邻 terminate/__cxa_throw，对照项目 15"回溯到 throw 点"的读法；③ case B bt 能同时看到"最初异常的 throw 帧 + 展开途中析构函数再抛的帧"（双重异常现场）；④ 口答 noexcept 违反 vs 未捕获异常的可分辨特征（bt 帧深度与回溯起点不同） |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「noexcept 与栈展开」（docs/gdb-core-dump.md 项目 20）。请在 gdb_dump/20_noexcept_unwind/ 给我 ~110 行：①noexcept 函数调用会 throw 的函数 → std::terminate → SIGABRT core（bt 含 noexcept 函数帧）②栈展开期间某对象析构函数再抛异常 → terminate → SIGABRT core（bt 有双重异常现场）；README 教 noexcept 的运行时语义、两阶段栈展开协议、析构默认 noexcept、"栈未展开"在 core 里的证据（对照项目 15），以及生产上 noexcept 移动构造与 swap 的正确用法边界。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

## 🗂️ 第五阶段：多线程与信号崩溃（项目 21-24）

> **目标**：多线程 core 里找到真凶线程，看懂 signal handler 帧，死锁这种"不崩的病"如何被 abort 定格成 core；C++ 线程在 C 线程手法之上另有 std::thread 自己的终止链

### [ ] 项目 21：多线程崩溃定位 —— 崩溃的另有其人，主线程只是路过

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~120 行（worker 线程解引用空指针崩溃 + 多 worker 中分辨肇事者） |
| **核心知识点** | info threads、thread N、thread apply all bt、LWP/线程号对应、崩溃线程 vs 嫌疑线程、每个线程独立栈 |
| **前置** | 项目 4 |
| **验收标准** | ① `info threads` 输出中崩溃线程带 `*` 标记，报告写明 LWP 号；② `thread apply all bt` 存档为 all_bt.txt；③ 报告指出主线程崩溃瞬间的位置（如在 pthread_join 等待）与肇事 worker 线程的崩溃行；④ 口答"core 记录的是所有线程的快照还是只记崩溃线程" |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「多线程崩溃定位」（docs/gdb-core-dump.md 项目 21）。请在 gdb_dump/21_mt_crash/ 给我 ~120 行：主线程派 3 个 worker，其中 2 号 worker 空指针解引用真实崩溃生成 core（其他线程停在正常工作/等待）；README 教 info threads 认崩溃线程（* 标记与 LWP）、thread apply all bt 全景快照、主线程"路过型"帧的解读。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 22：C++ 线程崩溃 —— std::thread 的终止链与 joinable 陷阱

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~130 行（① worker 线程函数抛未捕获异常 ② std::thread 对象析构时仍 joinable 两种） |
| **核心知识点** | 线程边界上没有隐式 catch（异常不能跨线程传播）、std::execute_native_thread_routine 启动链帧、"terminate called without an active exception"、joinable/detach/join 的 RAII 语义、shared_ptr 跨线程竞态（README 讲解：控制块竞态会崩但 core 非确定性，不产 core） |
| **前置** | 项目 15、21 |
| **验收标准** | ① case A SIGABRT 生成 core：bt 显示 execute_native_thread_routine 帧在 std::thread 启动链上，worker 业务帧可回溯到 throw 行；② case B SIGABRT 生成 core：stderr 横幅为 "terminate called without an active exception"，bt 出现 ~thread/terminate 帧，回溯到未 join 的业务行；③ `thread apply all bt` 对比 case A 与项目 21 的线程结构差异（terminate 链长在哪个线程）；④ 口答"为什么线程函数里抛异常不会传到主线程"与 join/detach 的正确姿势 |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「C++ 线程崩溃」（docs/gdb-core-dump.md 项目 22）。请在 gdb_dump/22_cpp_mt_crash/ 给我 ~130 行：①worker 线程函数抛异常无人捕获 → std::terminate → abort 真实生成 SIGABRT core（bt 经 execute_native_thread_routine）②创建 std::thread 后既不 join 也不 detach 就让其析构 → "terminate called without an active exception" SIGABRT core；README 教线程边界异常规则、两类 terminate 链在 bt 里的差异（对照项目 15/21）、shared_ptr 跨线程竞态为何非确定性不产 core、joinable 状态与 RAII 包装（jthread/scoped_thread）的防坑写法。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 23：信号处理函数内崩溃 —— bt 里的〈signal handler called〉

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~100 行（handler 里调用 printf 触发异常 + handler 里解引用空指针两种） |
| **核心知识点** | signal 帧（〈signal handler called〉标记）、async-signal-safe 函数白名单、handler 内调用 malloc/printf 的风险（重入死锁/二次崩溃）、嵌套 signal 帧 |
| **前置** | 项目 21 |
| **验收标准** | ① 两个 core 的 bt 中均出现 `<signal handler called>` 帧；② 报告指出 handler 中违反 async-signal-safe 的具体调用（printf 等）；③ case A 能展示嵌套 signal 帧（崩溃发生在信号处理上下文内的二次 SIGSEGV）；④ 口答 sigaction 的 SA_NODEFER/SA_RESETHAND 与二次崩溃的关系 |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「信号处理函数内崩溃」（docs/gdb-core-dump.md 项目 23）。请在 gdb_dump/23_sig_handler/ 给我 ~100 行：①SIGUSR1 的 handler 里调用 printf/malloc 触发死锁或异常路径 ②handler 里直接空指针解引用——真实崩溃生成 core；README 教识别 <signal handler called> 帧、async-signal-safe 白名单、signal 帧在 bt 里的含义。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 24：死锁触发 abort —— 给"不崩的病"拍遗照

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~130 行（AB-BA 双锁死锁 + watchdog 线程 alarm 超时 abort） |
| **核心知识点** | 死锁不产生信号、watchdog + abort() 拍照法、pthread_mutex_t.__owner 字段读锁持有者 LWP、多线程互等全景 |
| **前置** | 项目 21 |
| **验收标准** | ① 程序死锁 5 秒后由 watchdog abort 真实生成 SIGABRT core；② `thread apply all bt` 显示两个线程分别停在 pthread_mutex_lock，报告用 `print ((pthread_mutex_t*)&mtx)->__data.__owner` 读出对方 LWP 指认互等关系；③ 报告画出两线程 AB-BA 持锁/等锁关系（ASCII）；④ 口答"死锁为什么没有 core、生产上如何自动拍照" |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「死锁触发 abort」（docs/gdb-core-dump.md 项目 24）。请在 gdb_dump/24_deadlock_abort/ 给我 ~130 行：两线程 AB-BA 顺序加锁死锁，watchdog 线程 5 秒超时后 abort() 真实生成 SIGABRT core；README 教 thread apply all bt 找互等线程、读 mutex.__owner 指认锁持有者 LWP、死锁"拍照"方法论。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

## 🗂️ 第六阶段：生产化实战（项目 25-28）

> **目标**：把能力搬到生产语境——systemd 的 core 管理、无符号 core 的地址破译、C++ 符号的 demangle 与 pretty-printer、自动断案流水线

### [ ] 项目 25：systemd-coredump 与 coredumpctl —— 生产服务器的 core 管家

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~80 行（崩溃程序 + VM 内操作笔记脚本） |
| **核心知识点** | systemd-coredump 接管 core（core_pattern 管道模式生产默认）、journal 联动、coredumpctl list/info/dump/gdb、core 大小与保留策略 |
| **技术栈** | Lima VM（⚠️ 开工探活：`limactl create --name=gdb-vm template:ubuntu` 需网络下载；fallback 见下） |
| **⚠️ 风险** | Lima VM 首次创建需下载系统镜像，开工时先探活；fallback：privileged 容器内 `sysctl -w kernel.core_pattern='|/usr/local/bin/save-core.sh %e %p'` 自建管道 handler（OrbStack VM 内核，⚠️ 未实测，探活后择一路线） |
| **前置** | 项目 2 |
| **验收标准** | ① VM（或 fallback 容器）内程序崩溃后 `coredumpctl list` 能看到记录（含 SIGSEGV 与 PID）；② `coredumpctl info` 显示完整元数据；③ `coredumpctl gdb` 打开的 core 中 bt 定位到崩溃行；④ 笔记对比"容器裸 core_pattern vs systemd-coredump"两种生产的取舍 |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「systemd-coredump 与 coredumpctl」（docs/gdb-core-dump.md 项目 25）。请在 gdb_dump/25_coredumpctl/ 给我 ~80 行 + 步骤脚本：Lima Ubuntu VM 内安装 systemd-coredump，让程序真实崩溃后被 systemd 接管，coredumpctl list/info/dump/gdb 全流程；若 VM 探活失败改走 privileged 容器自建管道 handler 路线。README 记录两种路线步骤与取舍。附验收命令。只输出代码与脚本。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 26：无符号 core 断案 —— 生产上只有地址没有名字

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~100 行（崩溃程序 + 符号分离/剥离/addr2line 脚本） |
| **核心知识点** | strip 与符号表、separate debug files（objcopy --only-keep-debug + .gnu_debuglink/build-id）、addr2line、bt 全是地址帧的破译 |
| **前置** | 项目 3 |
| **验收标准** | ① `strip` 后的崩溃程序生成的 core，bt 全部显示为地址/`??`；② 用保留的符号文件 `addr2line -e` 把崩溃 PC 翻译回源码行，结果与带符号版 bt 的行号一致（两者输出并列写进报告）；③ 走通 `objcopy --only-keep-debug` → `strip` → `add-symbol-file` 三步，gdb 恢复出完整符号 bt；④ 口答生产上"符号文件该不该跟着二进制部署" |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「无符号 core 断案」（docs/gdb-core-dump.md 项目 26）。请在 gdb_dump/26_no_symbols/ 给我 ~100 行 + 脚本：崩溃程序做 objcopy --only-keep-debug 分离符号后 strip，运行真实生成 core；README 演示三种破译：addr2line 直译 PC、gdb add-symbol-file 恢复符号、build-id 自动查找。附"无符号 vs 恢复符号"对照验收命令。只输出代码与脚本。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 27：C++ 符号断案 —— demangle 与 pretty-printer

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~110 行（崩溃程序含 STL 容器与模板调用 + demangle/pretty-printer 对照脚本） |
| **核心知识点** | Itanium ABI name mangling、c++filt 命令行反修饰、gdb 的 set print demangle off/on、libstdc++ pretty-printers（print vector/string/map 的工程化输出）、info/disable pretty-printer、绕开 pretty-printer 直接读容器内部字段（_M_impl._M_start/_M_finish）、mangled 帧的 bt 读法 |
| **前置** | 项目 26 |
| **验收标准** | ① 崩溃生成 core，bt 含至少一个模板化 C++ 符号帧（vector/string 的 mangled 名）；② `c++filt` 翻译 mangled 名的结果与 gdb 默认 demangle 输出一致（两者并列写进报告）；③ `set print demangle off/on` 与 pretty-printer on/off 四种组合下 `print vec` 的输出对照齐全；④ `disable pretty-printer` 后手动按内部字段（`p vec._M_impl._M_start[0]` 等）读出容器元素，与 pretty 输出一致，报告说明何时需要"看裸内部" |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「C++ 符号断案」（docs/gdb-core-dump.md 项目 27）。请在 gdb_dump/27_cpp_symbols/ 给我 ~110 行：崩溃程序含 vector<int>/vector<string>/模板函数调用，真实崩溃生成 core，bt 里有 mangled C++ 符号帧；README/脚本演示 c++filt 翻译、gdb set print demangle off/on、pretty-printer on/off 对照（std::vector of length 3… vs _M_impl 裸内部）、disable pretty-printer 后手动读内部字段四种姿势，并说明与项目 26 无符号破译的关系（mangled 名也是线索）。附验收命令。只输出代码与脚本。`

**完成日期**：________
**踩坑记录**：________

---

### [x] ⛓️ 项目 28：自动断案流水线 —— 一条命令批量出事故报告

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~150 行（collect.sh：批量运行 → 收核 → gdb 批处理提取 → markdown 报告） |
| **核心知识点** | gdb -batch 无人值守、core 收集规范化（%e.%p 命名）、报告自动生成（信号/崩溃帧/locals/嫌疑行）、CI 集成思路 |
| **前置** | 项目 3、10 |
| **验收标准** | ① `bash collect.sh crashes/` 一条命令对 ≥5 个不同崩溃程序生成 5 份 markdown 报告；② 每份报告自动包含：信号类型、#0/#1 帧、崩溃源码行、关键局部变量值——缺一项算失败（用 grep 断言校验）；③ 报告明确输出"core 缺失"程序的特殊标记（模拟 OOM 情形可复用项目 12） |

**🤖 开始提示词**：
> `我要开始 gdb 断案清单项目「自动断案流水线」（docs/gdb-core-dump.md 项目 28）。请在 gdb_dump/28_pipeline/ 给我 ~150 行 collect.sh：遍历 crashes/ 下 ≥5 个崩溃程序（含 1 个不产 core 的特殊情形），统一 ulimit -c unlimited 运行收核、gdb -batch 提取信号/帧/locals、生成规范化 markdown 报告到 reports/，报告缺项时脚本自身报错。附验收命令（含 grep 断言）。只输出代码与脚本。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 🏁 项目 29：终极悬案卷 —— 12 案限时断案

| 项目信息 | 详情 |
|:---|:---|
| **行数** | 悬案现场 12 个（每个 ~80-120 行，由提示词分批生成后**遮蔽源码**只留二进制+core） |
| **核心知识点** | 全清单崩溃类型综合（C 3 案 + C++ 9 案，其中 2 个无符号案）、限时断案法、四要素事故报告（函数/行号/根因/修复建议） |
| **案卷构成** | ① NULL 偏移（C）② 栈溢出（C）③ 堆溢出坏元数据（C）④ string_view 悬垂 ⑤ lambda 悬垂捕获 ⑥ 智能指针 double delete ⑦ noexcept 违反 ⑧ 迭代器失效 ⑨ 未捕获异常 ⑩ vptr 破坏 ⑪ C++ 线程未捕获异常 ⑫ 死锁 abort——⑥⑨ 做无符号案 |
| **出卷系统** | ✅ 已建成（2026-11-29 实测 12/12 全绿）：`gdb_dump/29_cold_cases/`——`./run.sh generate` 一键出卷（exit 精确断言 → core → bt 模式断言 → 无符号案 addr2line/add-symbol-file 三关），`GDB_CASES="09 12"` 可只重出个案；现场在 `cases/`，答案卷与遮蔽源码在 `answers/`，自检证据在 `answers/evidence/` |
| **前置** | 项目 4-28 全部 |
| **⚠️ 风险** | 出题质量决定训练效果——出卷系统已把"core 能否唯一指认根因"做成断言链，任何一关失败即出卷失败 |
| **验收标准** | ① 12 案中 ≥10 份报告四要素齐全且定位行号正确（对照 answers/ 核分）；② 每案限时 ≤25 分钟，超时即停笔按当前报告计分；③ 含 2 个无符号案必须用 addr2line/add-symbol-file 破译；④ 错判的案子逐个复盘：错在哪个证据、正确证据链是什么 |

**🤖 开始提示词**：
> 出卷系统已建成，无需再批量生成——直接 `cd gdb_dump/29_cold_cases && ./run.sh generate`，按 README 的断案规则开卷。

**完成日期**：________
**踩坑记录**：________

---

## 📅 周计划

| 周次 | 内容 | 项目数 |
|:---|:---|:---:|
| **第 1 周** | 项目 1-3（地基：机制 + gdb 命令体系） | 3 |
| **第 2 周** | 项目 4-8（基础 C 崩溃图鉴） | 5 |
| **第 3 周** | 项目 9-12（堆内存深水区） | 4 |
| **第 4 周** | 项目 13-16（C++ 特有崩溃·基础） | 4 |
| **第 5 周** | 项目 17-20（C++ 特有崩溃·进阶：悬垂/闭包/智能指针/noexcept） | 4 |
| **第 6 周** | 项目 21-24（多线程与信号：C 手法 + C++ 终止链 + 死锁拍照） | 4 |
| **第 7 周** | 项目 25-28（coredumpctl / 无符号 / C++ 符号 / 流水线） | 4 |
| **第 8 周** | 项目 29（🏁 终极悬案卷 12 案限时断案） | 1 |

## 🏆 里程碑

- [ ] **完成项目 1-3** → 会开门：能让程序崩出 core，并用 gdb 第一眼看清崩溃现场
- [ ] **完成项目 4-8** → 基础法医：指针类 C 崩溃一眼定性，故障地址特征脱口而出
- [ ] **完成项目 9-12** → 堆内存法医：崩溃点≠案发现场也能回溯真凶，懂 OOM 与 core 缺失判别
- [ ] **完成项目 13-16** → C++ 法医（基础）：STL/异常/vptr 类 core 不再懵，能穿过 libstdc++ 帧定位业务锅
- [ ] **完成项目 17-20** → C++ 法医（进阶）：string_view/闭包/智能指针/noexcept 四类悬垂与终止链一眼定性，看得懂 C++ 生命周期 bug 的 core 形态
- [ ] **完成项目 21-24** → 并发法医：多线程 core 找到真凶线程，C++ 线程终止链与死锁拍照都拿手
- [ ] **完成项目 25-28** → 能上生产：无符号 core 破译、C++ demangle/pretty-printer、coredumpctl 管家、自动断案流水线
- [ ] **完成项目 29** → 悬案卷 ≥10/12 通关：限时断案，四要素报告全对

## 📝 每日日志

| 日期 | 项目 | 耗时 | 收获 | 踩坑 |
|:---|:---|:---:|:---|:---|
| | | | | |

## 🔧 环境配置

```bash
# 0. 已就绪（2026-11-11 实测）
#    - OrbStack 已装并可用：docker 29.8.2，linux/aarch64
#    - 实验镜像已构建：gdb-lab:ubuntu24
#      （Ubuntu 24.04 + gcc 13.3.0 + gdb 15.1 + valgrind 3.22 + cmake + strace + make，
#       apt 已换清华 ubuntu-ports 源并强制 IPv4；镜像 sha256:20e409d4…）
#    - core dump 在容器内开箱即用：core_pattern=core，配 --ulimit core=-1 即可

# 1. 每次开工：进入实验容器（标准姿势）
docker run --rm -it -v "$PWD":/work -w /work --ulimit core=-1 gdb-lab:ubuntu24

# 2. 容器内编译规范（core 分析必须 -g -O0，优化会扰乱行号与变量）
gcc -g -O0 -o app app.c        # C
g++ -g -O0 -pthread -o app app.cpp   # C++/多线程

# 3. 崩溃 → core → 断案 三连（每项目验收的固定模板）
ulimit -c unlimited && ./app; echo "exit: $?"          # 期待 139(SIGSEGV)/134(SIGABRT)
ls -la core*                                            # core 文件在
gdb -q -batch -ex bt ./app ./core                       # 定位崩溃行

# 4. 需安装（进阶项目 25，开工前先探活）
limactl create --name=gdb-vm template:ubuntu && limactl start gdb-vm
#   fallback（VM 失败时）：privileged 容器自建 core_pattern 管道 handler，
#   探活命令：docker run --rm --privileged gdb-lab:ubuntu24 \
#     sysctl -w kernel.core_pattern='|/bin/save-core %e %p'

# 5. 镜像维护注意（踩坑：不要用 docker build 改镜像）
#    OrbStack 下 buildkit 构建网络会卡死（普通容器网络正常），改镜像用 run+commit：
#    docker run -d --name tmp gdb-lab:ubuntu24 sleep infinity
#    docker exec -it tmp bash   # 改完
#    docker commit tmp gdb-lab:ubuntu24 && docker rm -f tmp
```

## ⚠️ 与已有清单的关系

| 已有清单 | 关系 |
|:---|:---|
| docs/cpp.md（C++ 语言特性 27 项目） | 互补：cpp.md 教"怎么写对"（clang++/ASan，macOS 本机）；本清单教"写错了怎么查"（g++/gdb，Linux 容器）。实验目录 `gdb_dump/`（与 `core/` 平级）独立编号，不占用 cpp.md 的 `core/NN` 扁平编号。ASan/valgrind 在 cpp.md 是"预防"，在本清单是"对照印证"。cpp.md 的 17-22 号（SFINAE/Concepts 等）与本清单编号无关，两套编号互不相扰 |
| docs/qt.md、docs/vtk.md | 无重叠，不涉及 |

## 📚 能力覆盖速查表（实测结论）

| 能力 | 计划 | 实测结论 |
|:---|:---|:---|
| 容器内 core dump（ulimit + core_pattern=core） | 项目 1-24 | ✅ 2026-11-11 E2E：SIGSEGV → core 413KB → gdb bt 精确定位 crash.c:5 |
| 容器内源码级 gdb（-g -O0） | 全部项目 | ✅ 行号/变量值/参数全部可见（gdb 15.1） |
| SIGABRT 产 core（glibc abort 链） | 项目 10/11/15/19/20/22/24/29 | ✅ 同机制（abort→core），项目内再逐个验证 |
| C++ 运行时链（__cxa_* / operator delete / _M_invoke） | 项目 15/18/19/20/22/27/29 | 项目内验证（__cxa_throw 链已在 15 实测） |
| macOS 宿主机 gdb | — | ❌ 无 gdb（仅 lldb-2103），故全清单走 Linux 容器 |
| docker build（buildkit）网络 | 镜像维护 | ❌ OrbStack 下 buildkit 构建卡死（普通容器网络正常）→ 改用 run+commit，镜像已按此法建成 |
| arm64 apt 直连 ports.ubuntu.com | 镜像构建 | ⚠️ 时通时断 → 镜像已内置清华 ubuntu-ports + ForceIPv4，apt update/install 全程顺畅 |
| systemd-coredump / coredumpctl | 项目 25 | ⚠️ 待验证（Lima VM 开工探活）；fallback：privileged 容器自建管道 handler |
| valgrind / strace 辅助印证 | 项目 9/11 | ✅ 镜像内已装（valgrind-3.22），可用 |
