# 19 · 智能指针误用：所有权误解的两种死法

> 智能指针不是"自动挡"，是所有权模型（ownership：一块内存的释放责任归谁的约定）的编译期翻译器——模型被误读，翻译出的析构照样杀人。**case A** 把一个 `new` 出来的指针交给两个 `unique_ptr`（双重所有权）：作用域收尾两份析构先后 `operator delete` 同一地址，glibc tcache key 检测当场拦截，SIGABRT（exit 134）；**case B** 把 `shared_ptr.get()` 的裸指针存下来长期用：`reset()` 释放后裸指针悬垂，256KB 大块 delete 即 munmap（解除内存映射），再读必 SIGSEGV（exit 139）。本实验解剖两条 bt（backtrace，回溯调用链）：同一条 glibc 检测链（对照项目 10 的 C 版 free 链），中间夹着 C++ 特有的所有权帧 `default_delete::operator()` 与 `~unique_ptr`——这是 bt 里认"C++ 崩溃"的特征帧。

## Background

智能指针的全部承诺建立在一个约定上：每个对象有且只有一份所有权。`unique_ptr` 是独占（exclusive ownership，移动才转移），`shared_ptr` 是共享（引用计数，拷贝加一、析构减一）。

误读模型的两种典型：以为 `unique_ptr` 构造是"再登记一个引用"（实为无条件接管），两个构造就是两份释放责任；以为 `get()` 出来的指针随智能指针同寿（实为借用，`reset`/析构后立即悬垂）。

现场识别还有一层：SIGABRT 的堆消息与 C 版一字不差（项目 10），但帧链里多出 C++ 特有帧。本项目两案各自真实崩出 core，解剖这条"C++ 帧夹层"。

## What

case A 的精确时序：析构次序与构造相反（b 先 a 后）。b 的析构先跑 `~Widget` 函数体、再 `operator delete`——释放成功，块进 tcache（glibc 线程级空闲块缓存）；a 的析构对同一地址重复释放，命中 tcache key 检测，`malloc_printerr` 报告后 abort。

case B 的精确时序：`HeavyWidget` 含 256KB payload，超过 mmap 阈值 128KB，`operator new` 走 mmap（内存映射分配）——`reset()` 释放时整段 munmap 归还内核；再读 `raw->id` 就是访问已解映射的地址，确定性 SIGSEGV。对照项目 9：小块 free 后页还映射着，时崩时不崩；大块悬垂"必崩"正是选它的原因。

| 案 | 误用 | 检测者 | 信号 | 取证手法 |
|:---|:---|:---|:---|:---|
| A 双重所有权 | 两个 unique_ptr 接管同一裸指针 | glibc tcache key | SIGABRT(134) | bt 帧链 + 消息复活（#5 参数栏） |
| B get() 逃逸 | reset 后继续用借来的裸指针 | 页已归还内核 | SIGSEGV(139) | x/16gx 报错 + mappings 对账 |

从误用到 core 的两条生成链：

![智能指针误用两案生成链：双重所有权 double delete 走 glibc abort，get() 逃逸悬垂读走 munmap 后 SIGSEGV，两条链各落一个 core](images/smart_ptr_crash.svg)

上图怎么读：上支是 case A——一次 `new`、两份接管、作用域收尾双重释放、glibc 拦截转 SIGABRT core；下支是 case B——`get()` 借出、`reset()` 整段 munmap、悬垂读转 SIGSEGV core。右下"取证与对照"卡是两条链的公共终点：A 靠 bt 帧链，B 靠 unmapped 对账。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/19_smart_ptr_crash/images/smart_ptr_crash.html)
> （或本地打开 [`images/smart_ptr_crash.html`](images/smart_ptr_crash.html)）。

**C/C++ 帧链对照**（本项目验收核心，对照项目 10）：

| bt 层 | 项目 10（C 版 double free） | 本案 case A（C++ double delete） |
|:---|:---|:---|
| 业务行 | #8 `main () at df_test.c:11`（free 显式写出） | #10 `case_a_double_ownership () at smart_ptr_crash.cpp:53`（析构隐式收尾） |
| C++ 适配层 | 无 | #9 `~unique_ptr` → #8 `default_delete<Widget>::operator()`（unique_ptr.h） |
| 释放入口 | #7 `__GI___libc_free` | 同左（`operator delete` 最终落到它） |
| 检测层 | #6 `_int_free` → #5 `malloc_printerr` | 同左——同一条 glibc 检测链、同一句消息 |
| 终止链 | #4 `__libc_message_impl` → #3 `abort` → SIGABRT | 同左 |

bt 里认"C++ 崩溃"的特征帧：`operator new/delete`、`default_delete`/`unique_ptr` 等模板帧、`__cxa_*`（异常链，项目 15）、`_M_invoke`（std::function，项目 18）、`_M_dispose`（shared_ptr 控制块）。看到任一，先想 C++ 生命周期，再想裸内存。

## When to Use

三件事发生时，本案的读法直接用：

- C++ 服务 SIGABRT 留 core，stderr 一句 `free(): double free detected in tcache 2`——按对照表穿过释放链找所有权误用
- C++ 服务 SIGSEGV，bt 只到业务行——查悬垂成员的"主人"是否已 `reset`/析构（本案 B 的对账手法）
- review 智能指针代码——`get()` 的返回值去向与 unique_ptr 构造参数的来源，就是本案两案的原型

什么时候不需要：已接 ASan（编译期插桩的内存错误检测器）或 valgrind 的开发期——当场报错带完整分配/释放栈，无需 core；纯 C 项目直接看项目 10。

| 线索 | 判断 | 验证 |
|:---|:---|:---|
| bt 有 default_delete/unique_ptr 帧 | C++ 所有权双重释放 | 对照本表帧序（logs/bt_a.txt） |
| bt 止于业务行 + 读悬垂地址崩 | 裸指针逃逸悬垂 | info proc mappings 对账 |
| 消息 free(): invalid pointer | 野指针释放，另一检测点 | 前缀不同，手法同项目 10 |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器。

**第一步：两案各自真实崩溃**（`./run.sh crash`）：

```text
=====> [crash] 两案各自真实崩溃：双重所有权 double delete(134) / get() 逃逸(139)
  ✅ ddel：exit 134，core 落盘
  ✅ stderr 横幅：free(): double free detected in tcache 2（glibc tcache key 检测）
  ---- 程序自述与 glibc 消息（stderr 原文） ----
  │ [A] 双重所有权：两个 unique_ptr 接管同一裸指针
  │   Widget(w1) 构造 @0xaaab170bc2b0
  │   raw = 0xaaab170bc2b0（只 new 了一次，却交了两份所有权）
  │   a、b 都自认独占 raw；析构次序与构造相反：b 先 a 后
  │   ~Widget(w1) 析构 @0xaaab170bc2b0
  │   ~Widget(
  │ ) 析构 @0xaaab170bc2b0
  │ free(): double free detected in tcache 2
  ⚠️  第二个 ~Widget 的 tag 已乱码：第一次 delete 把块挂进 tcache，前 16 字节被元数据覆盖
  ...（case B 的 bash 播报行略）...
  ✅ escape：exit 139，core 落盘
  │ [B] get() 裸指针逃逸：reset 之后继续用
  │   HeavyWidget(7) 构造 @0xffffb241f010（payload 256KB，走 mmap）
  │   raw = 0xffffb241f010 已存下（sp 仍是唯一所有者，引用计数 = 1）
  │   ~HeavyWidget(7) 析构 @0xffffb241f010
  │   sp.reset() 完成 —— payload 所在页已整段 munmap 归还内核
```

诚实预期：地址随 ASLR（地址空间随机化）每次运行不同；第二个 `~Widget` 的 tag 打印出乱码甚至换行（本案输出即断成两行）——第一次 delete 已把块挂进 tcache，元数据覆盖了 tag 的前 12 字节，这是"释放后内存立即被改写"的现场演示；两次 `~Widget` 同址是"同一对象析构两回"的铁证。exit 134 = 128+SIGABRT(6)，139 = 128+SIGSEGV(11)。

**第二步：core 断案**（`./run.sh analyze`，节选）：

```text
=====> [analyzeA] case A：bt 全链 —— 同一条 glibc 检测链，中间多出 C++ 所有权帧
  │ #5  malloc_printerr (str=str@entry=0xffff95d800f8 "free(): double free detected in tcache 2") at ./malloc/malloc.c:5775
  │ #7  __GI___libc_free (mem=<optimized out>) at ./malloc/malloc.c:3398
  │ #8  std::default_delete<Widget>::operator() (this=..., __ptr=0xaaab170bc2b0) at /usr/include/c++/13/bits/unique_ptr.h:99
  │ #9  std::unique_ptr<Widget, std::default_delete<Widget> >::~unique_ptr (...) at /usr/include/c++/13/bits/unique_ptr.h:404
  │ #10 case_a_double_ownership () at smart_ptr_crash.cpp:53
  │ #11 main (argc=2, argv=...) at smart_ptr_crash.cpp:74
  ✅ 业务回溯：smart_ptr_crash.cpp:53 —— 作用域收尾行（隐式析构就在这行展开）
  ✅ 三证同址：raw 与 a.get() 都是 0xaaab170bc2b0（b.get() 已清零——它先析构且"成功"过一次）

=====> [analyzeB] case B：bt 定位裸指针使用行 + info proc mappings 对账地址已 unmap
  │ #0  0x0000aaaac96e1210 in case_b_get_escape () at smart_ptr_crash.cpp:67
  │ 67	    std::printf("  raw->id = %d\n", raw->id);      /* ← 悬垂读：页已归还内核 */
  │ $1 = (HeavyWidget *) 0xffffb241f010
  │ 0xffffb241f010:	Cannot access memory at address 0xffffb241f010
  ✅ info proc mappings 对账：0xffffb241f010 不在任何映射区间——256KB 页已整段归还内核
```

诚实预期：bt 完整 12 帧见 logs/bt_a.txt（#0-#2 为 SIGABRT 投递帧 pthread_kill/raise）；x/16gx 的 `Cannot access memory` 经 stderr 打印，run.sh 已合并采集；B 案地址 0x…f010 是 mmap 块特征（区域起点+0x10 的块头）；analyze 阶段重新编译后 gdb 可能提示 `exec file is newer than core file`（重编译的 mtime 竞态，无害）。

## How It Works

### 手动断案 case A：frame 10 的三证同址

容器里执行 `gdb -q build/smart_ptr_crash cores/ddel/core`（transcript 逐字来自真实会话；地址随 ASLR 变）：

```text
(gdb) frame 10
#10 0x0000aaaad42c10b0 in case_a_double_ownership () at smart_ptr_crash.cpp:53
(gdb) info locals
raw = 0xaaab0d0142b0
a = std::unique_ptr<Widget> = {get() = 0xaaab0d0142b0}
b = std::unique_ptr<Widget> = {get() = 0x0}
```

三个槽位讲完整个案情：raw 未变；a 的析构卡在释放上、指针未及清零；b 已清零——它先析构并"成功"释放过一次。

对这块内存 `x/4gx raw`：前两个 qword 是 `0x0000000aaab0d014`（tcache next 的 safe-linking 保护值——glibc 2.32 起入库存档前把 next 与块位址>>12 异或；空链时 next 为 NULL，存的就是块位址>>12）与随机 key。验证保护算法：`0xaaab0d0142b0 >> 12` 恰等于该值。这 16 字节正是 case A 第二次析构里 tag 乱码的来源（tag 布局在块内偏移 4-19，前 12 字节与元数据重叠）。

### sized deallocation：size 参数确实传了，帧却看不见

`default_delete::operator()` 的反汇编（`objdump -d --demangle build/smart_ptr_crash`）：

```text
1a98: bl 15a4 <Widget::~Widget()>          ← 析构函数体先跑完返回
1a9c: mov x1, #0x14                         ← sizeof(Widget)=20 作为 size 参数
1aa4: bl df0 <operator delete(void*, unsigned long)@plt>
```

这就是 sized deallocation（C++14 起，`delete` 表达式把对象尺寸传给 `operator delete(void*, size_t)`）。但 libstdc++ 把它编译成对 `free` 的尾调用（`objdump` 该符号只见一条 `b` 跳转，不是 `bl` 调用）——返回地址还留在 `default_delete::operator()` 的 LR 里，abort 时栈上没有它的独立帧。同理 `~Widget` 的函数体在 `operator delete` 之前已返回，bt 里也看不到它：**#8 `default_delete::operator()` 就是"C++ 侧 delete 现场"的代表帧**。这是本案与预期差异最大、也最值得记住的一点。

### 手动断案 case B：两种悬垂取证的分工

```text
(gdb) x/16gx raw
0xffff801df010:	Cannot access memory at address 0xffff801df010
(gdb) info proc mappings
（全部区间中不存在 0xffff801df010 所在段——munmap 实锤）
```

大块（≥128KB 走 mmap）悬垂：页被整段归还，读它直接缺页 SIGSEGV，取证靠 mappings 对账。小块悬垂（项目 9）：页仍映射，x/16gx 读到 tcache 元数据，取证靠内容对比。同是悬垂，分配尺寸决定取证姿势。

## Pitfalls & Q&A

- **现象：bt 里找不到 `operator delete` 与 `~Widget` 的独立帧**。sized delete 是 libstdc++ 内部的尾调用、析构体先于释放返回——两者都不占栈帧。解法：认 #8 `default_delete::operator()`（unique_ptr.h:99）为 C++ delete 现场，再用 disassemble 验证调用关系。
- **现象：把 Widget 也改成 256KB 后，case A 从 exit 134 变成 139**。大块走 mmap，第一次 delete 即 munmap，第二次 free 读不到块头，直接 SIGSEGV 而非 abort。解法：case A 必须用小块（tcache 范围 ≤1032B）才能拿到确定性 glibc 拦截——两案尺寸差异是设计，不是疏忽。
- **现象：`p a` 报 cannot access 或显示乱码**。a 指向的块已在 tcache 里，pretty-printer 按对象解释空闲块。解法：用 `p a.get()`、`x/4gx raw` 读指针与元数据本身，别信渲染出的"字段"。

**Q1：release 和 reset 的语义差别？** `release()` 交出所有权：把指针还给你、自己变空、**不**释放——释放责任随之转移给调用者（忘 delete 就是泄漏）；`reset()` 就地处置：立即销毁现值（可顺手接管新值），释放责任始终在自己手里。验证：对同一 unique_ptr 依次 `release()` 后 `get()` 为 0 且原地址仍有效待释放，`reset()` 后原地址已失效（用本案 B 的 munmap 手法查证）。

**Q2：为什么两个 unique_ptr 接管同一指针必崩，而 shared_ptr 允许多份持有？** 这是所有权模型的设计差异：unique_ptr 独占是"零记账"约定——它不设控制块，构造即接管、析构即释放，两份接管就是两份释放、无人协调，必崩；shared_ptr 的多份持有由控制块（引用计数块）统一记账，最后一份析构才释放。验证：本案 core 里 a/b 各持一份指针且先后对同一地址释放（logs/bt_a.txt）；把案 A 改写为两个 `shared_ptr<Widget>` 共享 `new Widget` 则不再崩——计数归一。

**Q3：get() 的边界规则？** 三不：不存（返回值只够当次调用，存下来就在为悬垂埋雷）、不删（释放权归所有者，`delete sp.get()` 就是本案 A 的同款 double delete）、不长期持有（任何 `reset`/赋值/析构之后立即失效）。需要长期引用请用 `weak_ptr`（不持所有权、可用时 lock 升级）。验证：本案 B 的 bt——逃逸的 `raw` 在 `reset` 后读成员即崩，裸指针在 core 里的地址对不上任何映射（logs/bt_b.txt）。

**Q4：sized deallocation 是什么？** C++14 起编译器为 `delete` 表达式生成 `operator delete(void*, size_t)` 调用、把 `sizeof(T)` 作为 size 参数传入——分配器可按尺寸定位块、省去从指针反查块头，也为按尺寸分流的分配器（如 sized pools）铺路。libstdc++ 里它是对 `free` 的尾调用，故 bt 无独立帧。验证：How It Works 的 `objdump` 片段——`mov x1, #0x14` 后 `bl operator delete(void*, unsigned long)@plt`，size=20=sizeof(Widget)。
