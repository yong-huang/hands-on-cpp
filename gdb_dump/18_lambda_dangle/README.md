# 18 · lambda 捕获悬垂：闭包比被捕获者活得久

> lambda 按引用捕获一个堆对象、把闭包（closure，lambda 表达式生成的匿名对象，被捕获的变量存成它的成员）存进 std::function 回调，被捕获者 delete 之后延迟调用——闭包比被捕获者活得久，引用悬空。两个 case 各自真实崩溃生成 core（core dump，进程崩溃时操作系统转储的内存现场文件）：case A 写已 munmap 的堆页，确定性 SIGSEGV，bt 穿过 std::function 的 `_M_invoke` 模板帧落到 lambda 体的写入行；case B 调用空 std::function 抛 std::bad_function_call，无人捕获沿 terminate 链 abort（exit 134）。悬垂对账给出三方同址证据：闭包成员、SIGSEGV 故障地址 si_addr、`p &node` 指向同一地址，且 `info proc mappings` 查无此页。

## Background

case A 的模型是生产的"回调注册模式"：定时器、事件队列、observer（观察者）列表——注册回调时对象活着，真正触发时对象可能已析构。崩溃点（延迟调用处）与案发点（delete 处）隔着一整个生命周期，日志往往只剩"回调炸了"，看不到"谁先死的"。

悬垂访问能不能崩，取决于页还在不在。项目 9 的小块 free 后页仍映射（tcache，glibc 的线程级空闲块缓存，静默污染），项目 17 与本案都用大块让悬垂"必崩"：new BigNode 的 256KB 走 mmap 分配（≥128KB 的分配向内核直接要一段匿名映射），delete 时整段 munmap（页归还 OS），再访问就是未映射地址，确定性 SIGSEGV（段错误，访问无权限内存的信号）。

取证设计有个关键取舍：必须捕获"堆对象"的引用，不要捕获栈局部变量的引用再读。闭包里存的是稳定堆地址，释放后访问必崩；栈页始终映射着，读栈引用只会拿到垃圾值，垃圾指针再解引用不保证每次崩——确定性是断案的前提。

## What

`[&node = *big]` 按引用捕获：编译后闭包成员只是一个指针（一层间接），指向被捕获的堆对象。于是有两个独立的生命周期——闭包 cb 的（存活到调用结束）与被捕获者 big 的（delete 即终结），本案让后者先死。

经 std::function（通用可调用容器，类型擦除——把任意可调用物包成统一接口）调用还有个取证红利：bt（backtrace，回溯调用链）里会出现 `_M_invoke` 模板跳板帧，证明这是"经回调的间接调用"，不是直接函数调用。

case B 不涉及堆：function 处于空状态（声明后从未赋值）时调用它，libstdc++ 直接 throw std::bad_function_call（调用空 std::function 抛出的标准异常），无人捕获就沿 terminate 链终止——SIGABRT（abort() 发出的进程中止信号，bash 报 exit 134）。

| case | 死法 | 信号 | bt 特征 |
|:---|:---|:---|:---|
| A 引用捕获悬垂 | delete 后延迟调用，写已 munmap 的页 | SIGSEGV（139） | #0 lambda 体 → #3 `_M_invoke` → #5 业务调用行 |
| B 空 std::function | 未赋值直接调用，throw bad_function_call | SIGABRT（134） | terminate 链 + 调用行（项目 15 同链） |

![lambda 捕获悬垂：闭包与被捕获者的生命周期错位，两条终止路径与 _M_invoke 取证](images/lambda_dangle.svg)

上图怎么读：主路径是 case A 的四个时序——`cb = [&node = *big]`（big 是 256KB 堆对象，mmap 就位）→ delete big（munmap，案发点）→ 延迟调用经 `_M_invoke` 跳板 → SIGSEGV core；下方分支是 case B（空 function → bad_function_call → SIGABRT core）。取证卡给出 bt 读法、值/引用捕获的取证差异与 case B 终止链。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/18_lambda_dangle/images/lambda_dangle.html)
> （或本地打开 [`images/lambda_dangle.html`](images/lambda_dangle.html)）。

## When to Use

三件事发生时，本案的取证手法直接用：

- 崩在回调/定时器/异步任务里，bt 顶部出现 `_M_invoke`、`__invoke` 等帧——崩溃点不是案发点，要穿模板帧找业务行
- 回调"有时崩有时不崩"——先问被捕获者是堆还是栈、走不走 mmap，判断这次崩溃是不是确定性的（对照项目 9）
- stderr 报 `terminate called after throwing an instance of 'std::bad_function_call'`——空 function 被调用，bt 直接回溯调用行

什么时候不需要：回调由 shared_ptr/weak_ptr 管理生命周期（对象析构则回调失效）的代码；捕获列表全值捕获且无异步触发的代码——本案的悬垂前提不存在。

| 线索 | 判断 | 验证 |
|:---|:---|:---|
| bt #1 有 `_M_invoke` | 经 std::function 的间接调用 | `grep _M_invoke logs/bt_ref.txt` |
| si_addr == 闭包成员 | 引用捕获悬垂（一层间接） | `cat logs/dangling.txt` 三方同址 |
| #8 `__throw_bad_function_call` | 空 function 被调用 | `grep __throw logs/bt_empty.txt` |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器。

**第一步：两个 case 真实崩溃**（`./run.sh crash`）：

```text
=====> [crash] 两个 case 真实崩溃生成 core（引用悬垂 SIGSEGV / 空 function SIGABRT）
./run.sh: line 60:    17 Segmentation fault      (core dumped) ../../build/lambda_dangle ref > ref_stderr.log 2>&1
  ✅ ref：exit 139（写已 munmap 的堆页），core 落盘
./run.sh: line 67:    19 Aborted                 (core dumped) ../../build/lambda_dangle empty > empty_stderr.log 2>&1
  ✅ empty：exit 134，core 落盘
  ✅ stderr 横幅：terminate called after throwing an instance of 'std::bad_function_call'
  ---- 两个 case 的程序自述（stderr 原文） ----
  │ [ref] new BigNode: 256KB（> 128KB 阈值 → 走 mmap 分配）
  │ [ref] 回调已注册进 std::function（闭包持有 *big 的引用）
  │ [ref] delete big —— 256KB 块 munmap 归还 OS，引用悬空
  │ [ref] 延迟调用 cb()（模拟定时器/回调触发）
  │ [empty] std::function<void()> f; —— 声明后未赋值（空状态）
  │ [empty] 直接调用 f() —— bad_function_call 即将起飞
  │ terminate called after throwing an instance of 'std::bad_function_call'
  │   what():  bad_function_call
```

诚实预期：自述打印在崩溃前全部落袋（程序启动时用 setvbuf 关闭 stdio 缓冲——否则崩溃瞬间未刷新的输出会丢）。行首的 `Segmentation fault (core dumped)` / `Aborted (core dumped)` 是 bash 的进程播报，PID 每次不同；地址段随 ASLR（地址空间布局随机化）每次运行不同。

**第二步：bt 穿模板帧 + 悬垂对账 + case B 链**（`./run.sh analyze`）：

```text
=====> [analyzeA] case A：bt 穿过 _M_invoke 模板帧 —— 回调链的读法
  │ ...（gdb 加载 core 的线程调试头 5 行与重复的 #0 摘要略；地址随 ASLR 每次不同，全文见 logs/bt_ref.txt）...
  │ #1  0x0000aaaacbf613c0 in std::__invoke_impl<void, case_ref()::<lambda()>&>(std::__invoke_other, struct {...} &) (__f=...) at /usr/include/c++/13/bits/invoke.h:61
  │ #2  0x0000aaaacbf61274 in std::__invoke_r<void, case_ref()::<lambda()>&>(struct {...} &) (__fn=...) at /usr/include/c++/13/bits/invoke.h:111
  │ #3  0x0000aaaacbf61144 in std::_Function_handler<void(), case_ref()::<lambda()> >::_M_invoke(const std::_Any_data &) (__functor=...) at /usr/include/c++/13/bits/std_function.h:290
  │ #4  0x0000aaaacbf615cc in std::function<void()>::operator() (this=0xfffffa8cd3f8) at /usr/include/c++/13/bits/std_function.h:591
  │ #5  0x0000aaaacbf60de0 in case_ref () at lambda_dangle.cpp:48
  │ #6  0x0000aaaacbf60fd4 in main (argc=2, argv=0xfffffa8cd5d8) at lambda_dangle.cpp:73
  ✅ bt 链：#0 lambda 体（lambda_dangle.cpp:41 写入行）→ #3 _M_invoke 跳板 → #5 case_ref（:48 调用行）

=====> [dangling] 悬垂对账：闭包成员 = si_addr = p &node，映射区间查无此页
  │ 闭包成员（x/1gx 0xfffffa8cd3f8）＝ 0xffff8c0cf010
  │ SIGSEGV 故障地址 si_addr ＝ 0xffff8c0cf010
  │ p &node（悬垂引用本身）　　＝ 0xffff8c0cf010
  ✅ 三方同址：闭包里存的就是悬垂堆指针（引用捕获 = 一层间接）
  ✅ 对账：0xffff8c0cf010 不在任何映射区间（delete → munmap，页已归还 OS）
  ✅ 正对照：崩溃 PC（代码段）在同一张映射表的区间里找得到 —— 尺子有效，查无此页是真没了

=====> [analyzeB] case B：terminate 链 —— bad_function_call 从空 function 起飞
  │ ...（#0-#3 为 SIGABRT 投递帧 pthread_kill/raise/abort，略）...
  │ #4  0x0000ffff9f39d4d8 in __gnu_cxx::__verbose_terminate_handler() () from /lib/aarch64-linux-gnu/libstdc++.so.6
  │ #6  0x0000ffff9f390e04 in std::terminate() () from /lib/aarch64-linux-gnu/libstdc++.so.6
  │ #7  0x0000ffff9f39a908 in __cxa_throw () from /lib/aarch64-linux-gnu/libstdc++.so.6
  │ #8  0x0000ffff9f3914f0 in std::__throw_bad_function_call() () from /lib/aarch64-linux-gnu/libstdc++.so.6
  │ #9  0x0000aaaadd8c15bc in std::function<void()>::operator() (this=0xffffdb15f6b8) at /usr/include/c++/13/bits/std_function.h:590
  │ #10 0x0000aaaadd8c0eb8 in case_empty () at lambda_dangle.cpp:61
  │ #11 0x0000aaaadd8c1000 in main (argc=2, argv=0xffffdb15f898) at lambda_dangle.cpp:76
  ✅ case B 业务回溯：case_empty () at lambda_dangle.cpp:61 —— 空 function 的调用行就在 terminate 链上
```

诚实预期：三方同址的地址每次运行不同，但"三方相等 + 映射表查无"的模式每次一致。case B 的 #4-#7 terminate 链与 #10 业务行稳定；`_M_invoke` 的头文件行号（std_function.h:290/591）来自容器内固定的 g++ 13.3。载入 core 时的 pthread_kill.c warning 属正常。PC（program counter，程序计数器——崩溃时正在执行的指令地址）与栈地址都随 ASLR 变化。

## How It Works

### 手动断案：穿 _M_invoke 找悬垂引用

容器里执行 `gdb -q build/lambda_dangle cores/ref/core`（transcript 逐字来自真实会话；地址每次运行不同）：

```text
#0  0x0000aaaacbf60d2c in operator() (__closure=0xfffffa8cd3f8) at lambda_dangle.cpp:41
41	        node.data[0] = 'X';                 /* ← 悬垂写入点：node 编译后是闭包里的指针 */
#3  0x0000aaaacbf61144 in std::_Function_handler<void(), case_ref()::<lambda()> >::_M_invoke(const std::_Any_data &) (__functor=...) at /usr/include/c++/13/bits/std_function.h:290
#4  0x0000aaaacbf615cc in std::function<void()>::operator() (this=0xfffffa8cd3f8) at /usr/include/c++/13/bits/std_function.h:591
#5  0x0000aaaacbf60de0 in case_ref () at lambda_dangle.cpp:48
```

读法自底向上：#5 业务调用行 cb() → #4 std::function 的 operator() → #3 `_M_invoke`（类型擦除跳板）→ #0 lambda 体。崩溃没有跳进垃圾代码（对照项目 9 的函数指针夺舍），而是停在 lambda 体的写入行——引用悬垂的崩点就是"解引用悬垂指针"本身，与案发点由这一层间接相连。

`__closure=0xfffffa8cd3f8` 是闭包对象地址，与 #4 的 this 相同——闭包整体住在 std::function 的小对象缓冲里（8B 的指针成员塞得进 16B 缓冲，不另行分配）。悬垂对账三步（run.sh 已自动做，手动等价命令）：

```text
(gdb) x/1gx 0xfffffa8cd3f8
0xfffffa8cd3f8:	0x0000ffff8c0cf010        ← 闭包成员：指向 big 的指针（悬垂）
(gdb) p/x $_siginfo._sifields._sigfault.si_addr
$1 = 0xffff8c0cf010                ← si_addr，内核报的故障地址：写 node.data[0] 踩的页
(gdb) p &node
$2 = (BigNode *) 0xffff8c0cf010    ← 悬垂引用本身
```

三方同址：闭包里存的、CPU 踩的、调试器读到的，是同一个地址——引用捕获只有一层间接，实锤。

最后 `info proc mappings` 对账：该地址不在任何映射区间。注意 core 的映射表只登记文件映射（二进制与动态库），匿名页（堆、栈、mmap 区）不列——munmap 掉的页连"匿名区间"都算不上。正对照是崩溃 PC：它落在二进制代码段的区间里。同一把尺子，量出"还在"与"真没了"两种结果。

### case B 的终止链与项目 15 的异同

链完全同构：throw → `__cxa_throw` 无人接住 → std::terminate → `__verbose_terminate_handler` 打印 stderr 两行 → abort。差别在 throw 点：项目 15 的 throw 在业务函数里，bt #7 与业务帧相邻；本案的 throw 在 libstdc++ 内部（operator() 检查空状态后调 `__throw_bad_function_call`），业务帧是"调用行"而非"throw 行"——回溯到 lambda_dangle.cpp:61 就到头了。

### 为什么 256KB 保证必崩

glibc 对 ≥128KB 的分配直接 mmap、释放时 munmap，页归还 OS——大块 free 是"真消失"，小块 free 是"静默换主"（项目 9）。验证：把 BigNode 的数组改小到 64KB 重新编译，case A 多半不再崩（读到 tcache 污染的旧数据），症状从"必崩"退化为"静默"——这正是项目 17 与本案都用大块的原因。

## Pitfalls & Q&A

- **现象：`p node` 报 requires 262144 bytes**。node 是引用，gdb 按值解引用整个 BigNode 超过 max-value-size 上限。解法：取地址用 `p &node`，或从 `__closure` 成员读指针（How It Works 的三方对账）。
- **现象：mappings 里找不到自己的堆和栈**。core 的 `info proc mappings` 只登记文件映射，匿名页不列。解法：判断"地址死了没有"看它是否落进任何列出区间，并用代码段 PC 做正对照验尺子。
- **现象：把捕获改成 `[=]`（值捕获）后不崩了**。值捕获把 *big 整个拷进闭包，delete big 后闭包持有自己的副本，访问合法——副本能救运行时，也改变 core 里的证据形态（Q1）。

**Q1：值捕获 vs 引用捕获，core 里的取证差异？** 引用捕获：闭包成员是一个指针（一层间接），x/1gx 读出的是悬垂堆地址，要靠 mappings 对账定性；值捕获：数据就在闭包对象成员里（成员是 BigNode 的副本），core 里直接读到内容，无间接、无对账必要。判别：bt 里 `p &node`——引用捕获给出闭包之外的地址，值捕获给出落在 `__closure` 附近的地址（副本在闭包内部）。

**Q2：生产回调/定时器注册模式的防悬垂手段？** 三层：值捕获（拷贝进闭包，代价是拷贝与状态分裂）；生命周期管理（shared_ptr 值捕获持有所有权，或 weak_ptr + lock 判活后再调用，对象已死则回调自动跳过）；取消机制（对象析构时从注册表注销，定时器的 cancel token 是同型）。core 取证时三者缺一、且 bt 有 `_M_invoke`，按本案手法对账。

**Q3：为什么线程/异步场景 [&] 是重灾区？** 同步作用域里 [&] 天然安全（引用不逃逸）；异步触发意味着闭包必然比某个栈帧活得久——按引用捕获的栈变量在触发时已销毁，且连"必崩"都保证不了（栈页仍映射，读到垃圾值）。项目 21 的多线程崩溃里回调经队列跨线程执行，是本案模型的并行版。规则：逃逸作用域的 lambda 用值捕获，或用 `[&node = *big]` 这类命名捕获并自证生命周期。

**Q4：bad_function_call 与项目 15 未捕获异常的异同？** 同一条 terminate 链、同样的 exit 134、同样的 stderr 横幅格式。差异在三点：异常类型（标准库的 bad_function_call vs 业务 runtime_error）、throw 点（libstdc++ 内部 vs 业务行，bt 里业务帧的含义因此不同）、可预防性（调用前 `if (f)` 判空即可避免）。bt 判别：#8 出现 `__throw_bad_function_call` 即本案。
