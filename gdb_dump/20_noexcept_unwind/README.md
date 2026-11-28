# 20 · noexcept 与栈展开：terminate 的另外两个入口

> 项目 15 的异常"合法起飞、无人接住"；本项目的异常死在半路——撞上禁止异常的墙。两案并排：case A 异常试图逃出 `noexcept` 函数（违规点在 `cleanup` 帧）；case B 两阶段栈展开（stack unwinding）途中析构函数再抛异常（双重异常，bt 同框 `work` 首抛与 `~Guard` 再抛）。实测两案的 bt 链都比 15 多 3 环（`__cxa_throw → _Unwind_RaiseException → __gxx_personality_v0 → __cxa_call_terminate`）——unwinder 本体上镜；而 `disassemble cleanup` 显示函数体 5 条指令里没有 terminate 调用：暗桩不在指令流里，在展开表（LSDA）里。两案调用方帧完整保留，`info locals` 读出局部变量——栈未展开的铁证。

## Background

项目 15 的异常是"顶层没人接住"——两阶段找完全栈才 terminate；本项目是"半路在禁止异常的地方出现异常"，直接 terminate。两个入口：异常飞越明确承诺"不抛"的帧（`noexcept` 违反），或在一趟未完成的清理（析构）里再炸一次（双重异常）。

这两种 terminate 在 core 里的形态与 15 不同：unwinder 自己出现在 bt 里，链多 3 环；且**栈从未真正展开**——异常在第二阶段开始（或本轮展开）之前就被拦下，调用方帧连同局部变量原封定格。本实验两案各自真实崩出 SIGABRT core，给出逐帧通读、暗桩定位与"栈未展开"的取证方法，并与 15 的读法逐项对照。

## What

三个入口共用同一条链尾（terminate → abort → SIGABRT），但中途形态决定 bt 读法；三案的 terminate 都发生在任何帧被真正弹出之前，栈帧全部在场：

| 入口 | 谁触发 terminate | bt 特征 | stderr 打印的 what() |
|:---|:---|:---|:---|
| 未捕获（项目 15） | 两阶段找完全栈，无人接住 | `terminate → __cxa_throw → 业务帧` 两帧相邻 | 抛出的那个异常 |
| noexcept 违反（case A） | 第一阶段走到 noexcept 帧掉头 | 链多 3 环，`cleanup` 帧在链上 | 抛出的那个异常 |
| 展开途中析构再抛（case B） | 第二阶段析构里 throw，被析构隐式 noexcept 拦下 | 双 throw 帧同框（`work` + `~Guard`） | **第二个**异常（实测） |

两案的完整路径（noexcept 像隧道口的禁行牌：违规车不用找出口，路口 personality routine 当场拦截）：

![noexcept 违反与展开途中析构再抛：两案撞上禁抛墙汇入 terminate，栈帧完整定格，bt 读法对照 15](images/noexcept_unwind.svg)

上图怎么读：上两条泳道各走一种入口——case A `helper` 抛异常飞越 `cleanup() noexcept` 帧被拦，case B `work` 首抛后第二阶段跑 `~Guard` 析构再抛（双重异常）；两条路径汇入 `std::terminate` → `abort → SIGABRT core`，证据卡给出 bt 读法与 stderr 的实测差异。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/20_noexcept_unwind/images/noexcept_unwind.html)
> （或本地打开 [`images/noexcept_unwind.html`](images/noexcept_unwind.html)）。

## When to Use

三件事发生时，本案的读法直接用：

- exit 134、stderr 是 terminate 横幅，但 bt 里 `__cxa_throw` 与业务帧**不**相邻——先找 `__cxa_call_terminate`
- bt 同时出现两个 throw 帧或一个析构帧——双重异常现场，第二个异常才是压垮进程的那个
- 评估"这个析构函数里能不能写 throw"、或给移动构造补 `noexcept` 之前——先看清违反承诺的代价

什么时候不需要：异常路径有 catch 且析构只做内存释放的代码；需要自定义 terminate 行为用 `std::set_terminate`（项目 15 Q3 已演示）。

| 崩溃形态 | 定性 | 下一步 |
|:---|:---|:---|
| 链含 `__cxa_call_terminate` + 业务帧全部在场 | noexcept 违反，栈未展开 | 回溯违规帧的调用方，`info locals` 验活 |
| 双 throw 帧同框（首抛 + 析构再抛） | 双重异常 | 修析构（吞掉或延迟报告），catch 帮不上 |
| `terminate → __cxa_throw → 业务帧` 相邻 | 未捕获异常 | 项目 15 的读法 |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器。

**第一步：两案各自真实崩溃**（`./run.sh crash`）：

```text
=====> [crash] 两 case 各自真实崩溃：noexcept 违反(134) / 展开途中析构再抛(134)
  ✅ 编译期预告：g++ -Wterminate 已警告 case B 析构里的 throw 必然 terminate
  ✅ A：exit 134，core 落盘
  ✅ A stderr：what() 打印的是抛出的异常本体（boom from helper）
  ✅ B：exit 134，core 落盘（catch 齐全也拦不住双重异常）
  ✅ B stderr 实测：what() 打印的是第二个异常（second boom during unwinding），不是 first boom
```

case B 的 stderr 原文（logs 与 `cores/b/b_stderr.log` 一致）：

```text
main: case B —— 栈展开期间析构再抛 → terminate
B: Guard(resource) 构造
B: work 抛出第一个异常（first boom，开始两阶段栈展开）
B: ~Guard(resource) 析构（栈展开途中，即将再抛）
terminate called after throwing an instance of 'std::runtime_error'
  what():  second boom during unwinding
```

**第二步：两 core 并排断案**（`./run.sh analyze`，bt 地址段随 ASLR 每次运行不同）：

```text
=====> [analyzeA] case A 的 bt：terminate 链 + noexcept 帧 + 栈未展开证据
  │ #6  __cxa_call_terminate () from /lib/aarch64-linux-gnu/libstdc++.so.6
  │ #7  __gxx_personality_v0 () from /lib/aarch64-linux-gnu/libstdc++.so.6
  │ #9  _Unwind_RaiseException () from /lib/aarch64-linux-gnu/libgcc_s.so.1
  │ #10 __cxa_throw () from /lib/aarch64-linux-gnu/libstdc++.so.6
  │ #11 helper_that_throws () at noexcept_unwind.cpp:17
  │ #12 cleanup () at noexcept_unwind.cpp:24
  │ #13 stage_a_run () at noexcept_unwind.cpp:33
  ✅ A：noexcept 帧 cleanup 与 terminate 链同框；调用方 stage_a_run 在场且 checkpoint=42 仍可读——栈未展开
=====> [analyzeB] case B 的 bt：最初异常的 throw 帧 + 展开途中析构再抛帧（双重异常现场）
  │ #11 Guard::~Guard (this=0xfffffc8a4f90, __in_chrg=<optimized out>) at noexcept_unwind.cpp:49
  │ #12 work () at noexcept_unwind.cpp:58
  │ $1 = {name = 0xaaaaaca71180 "resource"}
  │ $2 = 0xaaaaaca71180 "resource"
  ✅ B：#11 ~Guard(:49 再抛) 与 #12 work(:58 首抛侧) 同框——双重异常现场；work 与 ~Guard 两帧各自读到同一个 Guard
```

诚实预期：`checkpoint = 42`、`$1/$2` 同地址（同一个 Guard 对象）稳定；#0-#5 的投递帧与 `??` 无名帧、线程 id、所有地址每次运行不同。g++ 的 `-Wterminate` 警告与载入 core 的 pthread_kill.c warning 属正常（前者正是本项目的编译期教材）。`work` 帧落点是 :58（throw 语句 :57 的下一行）——帧 pc 是返回地址，见 Pitfalls。

## How It Works

### case A 的 bt 通读与"栈未展开"取证

容器里 `gdb -q build/noexcept_unwind cores/a/core`（transcript 逐字来自真实会话，地址随 ASLR 变）。#10 `__cxa_throw` 往下不再紧邻业务帧——中间隔着 unwinder 本体：

```text
#6  __cxa_call_terminate () from /lib/aarch64-linux-gnu/libstdc++.so.6
#7  __gxx_personality_v0 () from /lib/aarch64-linux-gnu/libstdc++.so.6
#9  _Unwind_RaiseException () from /lib/aarch64-linux-gnu/libgcc_s.so.1
#10 __cxa_throw () from /lib/aarch64-linux-gnu/libstdc++.so.6
#11 helper_that_throws () at noexcept_unwind.cpp:17     ← 异常起飞
#12 cleanup () at noexcept_unwind.cpp:24                ← 违规点：noexcept 帧
#13 stage_a_run () at noexcept_unwind.cpp:33            ← 调用方帧完整保留
#14 main (argc=2, argv=0xffffe9309a88) at noexcept_unwind.cpp:78
```

读法与 15 的差别：**回溯起点不是 `__cxa_throw` 下的那一帧**——先穿过多出的 3 环才回到业务栈。选帧验证调用方还活着：

```text
(gdb) frame function stage_a_run
#13 0x0000aaaadd290da8 in stage_a_run () at noexcept_unwind.cpp:33
(gdb) info locals
checkpoint = 42
```

`checkpoint` 还在、值还对——异常从未穿过 `stage_a_run` 帧，析构函数一次没跑、一帧没弹（验证：`grep "checkpoint = 42" logs/bt_a.txt`）。这就是"栈未展开"的取证：帧在场 + 局部变量可读，双证据。

### 暗桩在哪：disassemble 的缺席证据

`noexcept` 的运行时语义：违反**不是未定义行为**，而是直达 `std::terminate` 的确定路径。直觉以为编译器在函数里铺了暗桩代码，反汇编却显示函数体干干净净（`logs/disasm_a.txt`）：

```text
(gdb) disassemble cleanup
   0x0000000000000d6c <+0>:	stp	x29, x30, [sp, #-16]!
   0x0000000000000d70 <+4>:	mov	x29, sp
   0x0000000000000d74 <+8>:	bl	0xd18 <helper_that_throws()>
   0x0000000000000d78 <+12>:	nop
   0x0000000000000d7c <+16>:	ldp	x29, x30, [sp], #16
   0x0000000000000d80 <+20>:	ret
```

5 条指令里没有 terminate 调用（验证：`grep -i terminate logs/disasm_a.txt` 无命中）。暗桩在**展开表**里：编译器把"此帧禁穿越"写进函数的 unwind table（LSDA，语言特定的展开数据），第一阶段 unwinder（`__gxx_personality_v0`）查表发现 cleanup 帧禁止异常通过，调 `__cxa_call_terminate` 掉头进 terminate——bt 里 #6/#7 两帧就是暗桩被触发的现场。

### case B：双重异常现场与第二个 what()

两阶段协议（Itanium ABI）：第一阶段沿栈反向扫描有无匹配 catch（不执行任何代码）；找到才有第二阶段——反向重走各帧、逐个调用局部对象的析构。case B 的时间线：`work` 首抛 → 第一阶段发现 `stage_b_run` 的 catch → 第二阶段开始、展开到 `work` 帧跑 `Guard` 的析构 → `~Guard` 再抛 → 析构隐式 noexcept 拦下第二个异常 → terminate。所以 bt 同时有：

```text
#11 Guard::~Guard (this=0xfffffc8a4f90, __in_chrg=<optimized out>) at noexcept_unwind.cpp:49
#12 work () at noexcept_unwind.cpp:58
(gdb) p g
$1 = {name = 0xaaaaaca71180 "resource"}
(gdb) down
(gdb) p this->name
$2 = 0xaaaaaca71180 "resource"
```

`$1` 与 `$2` 同地址——从 `work` 帧与 `~Guard` 帧读到的是同一个对象（验证：`grep resource logs/bt_b.txt`）。stderr 打印的是**第二个**异常的 what()：terminate 时 verbose 处理器报"当前在场的异常"，第二个 throw 已把 first boom 顶下台（验证：`grep -c "what():  first boom" cores/b/b_stderr.log` 为 0）。

### 析构函数为什么默认 noexcept

C++11 起析构隐式 `noexcept(true)`：栈展开本身就依赖析构"不抛"——若清理代码还能炸，展开器将永无宁日，标准干脆规定析构里的 throw 直达 terminate。g++ 在编译期就把这笔账算给你看（`logs/compile_warn.txt`）：`warning: 'throw' will always call 'terminate' [-Wterminate]`。给析构标 `noexcept(false)` 是合法的逃生门，但代价是异常若在展开途中从它逃出仍会 terminate（展开途中无人能接）。

## Pitfalls & Q&A

- **现象：bt 的 #5/#8 是 `?? ()` 无名帧**。libstdc++/libgcc 内部帧没导出符号。解法：主链认 `__cxa_throw → _Unwind_RaiseException → __gxx_personality_v0 → __cxa_call_terminate`，无名帧跳过。
- **现象：`frame function work` 后 `p g` 报 No symbol**。gdb 一次只有一个"当前帧"，选错帧就看错了作用域；`up` 向调用方走（#号变大），`~Guard` 在 work 内侧要 `down`。解法：先 `frame function work` 再 `p g`，再 `down` 到析构帧。
- **现象：case B 的 `work` 帧落点 :58 不是 throw 行 :57**。帧 pc 是调用 `__cxa_throw` 后的返回地址，行号落点可能是 throw 的邻行。解法：帧名与函数在场即定性，不苛求行号逐字对齐。

**Q1：noexcept 违反与未捕获异常，在 core 里怎么分辨？** 看链深与回溯起点：15 是 `terminate → __cxa_throw → 业务帧` 两帧相邻；20 两案链多 3 环（unwinder 本体上镜），回溯要先穿过它们。再验 stderr：case B 打印的是第二个异常的 what()。验证：`grep __cxa_call_terminate logs/bt_a.txt`——15 的 core 里没有，20 两案必有。

**Q2：移动构造标 noexcept 的真正收益是什么？** `std::vector` 扩容搬运元素时走 `move_if_noexcept`：移动构造可能抛异常就改用**拷贝**（保强异常安全）。标了 `noexcept` 容器才敢用移动——收益是性能，不是"违反了会 terminate"的那条规则本身。验证：对含堆成员的类分别标/不标 noexcept，扩容时断点数移动 vs 拷贝构造次数。

**Q3：noexcept 函数里能 catch 后吞掉异常吗？** 能。terminate 只在异常**逃出**该函数时触发；函数体内正常 try/catch 处理掉就不违规——`noexcept` 约束的是函数边界，不是函数体内。验证：写一个 `noexcept` 函数体内 `try { throw ...; } catch (...) {}`，正常运行退出，core 链不会出现。

**Q4：析构里吞异常有什么争议，怎么写才稳？** 争议：吞掉错误等于销毁证据——资源回收失败的现场没人看得见；但任其抛出又必然 terminate。防御性写法：析构体内 `try { cleanup(); } catch (const std::exception &e) { /* 记日志 */ }`，必要时用 `std::uncaught_exceptions()` 判断"是否正在展开"再决定报告策略。真正必须抛的清理失败，交给显式的 `close()/commit()` 让调用方接，析构只兜底。
