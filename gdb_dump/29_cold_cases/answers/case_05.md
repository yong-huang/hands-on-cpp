# 案 05 · 事件总线：收盘后晚到的行情事件

> 源码 `event_bus.cpp`（行情事件总线：QuoteSession 分配 256KB 快照缓冲并订阅 ticks 通道，收盘释放缓冲，盘后补偿窗口照常派发晚到事件）

**现象**：exit 139（SIGSEGV）；stderr：无（SIGSEGV 无 glibc/terminate 横幅；崩溃前自述已打印到 stdout，stderr.txt 为空）

**四要素**：
- 崩溃函数：`QuoteSession 构造期注册的 lambda（QuoteSession::QuoteSession(...)::{lambda(unsigned long)#1}::operator()）`
- 案发行号：`event_bus.cpp:65`（`snap.session_seq = seq;`——事件序号盖到快照头）
- 根因：lambda 以引用捕获堆上快照缓冲 `[&snap = *arena_]`（闭包里只存缓冲地址，不持有内存）；会话析构 delete 名下缓冲——262152 字节远超 128KB 大块映射阈值，free 即整段 munmap 归还内核；总线登记的订阅回调仍在册，盘后派发晚到事件时回调写已归还的缓冲 → 写未映射地址必崩
- 修复建议：会话收盘时先从总线注销订阅（回调生命周期不得长过被捕获对象），或改按值/共享所有权捕获

**证据链**（评分点）：

1. bt 经 std::function 的 `_M_invoke` 跳板帧回到业务行——证明"这是回调触发，不是直调"（真实输出）：

```text
#0  0x0000aaaae1101e28 in QuoteSession::QuoteSession(EventBus&, char const*)::{lambda(unsigned long)#1}::operator()(unsigned long) const (__closure=0xaaab0c11a360, seq=4113306) at answers/sources/case_05/event_bus.cpp:65
65	            snap.session_seq = seq;
#1  0x0000aaaae11043e8 in std::__invoke_impl<void, QuoteSession::QuoteSession(EventBus&, char const*)::{lambda(unsigned long)#1}&, unsigned long>(std::__invoke_other, QuoteSession::QuoteSession(EventBus&, char const*)::{lambda(unsigned long)#1}&, unsigned long&&) (__f=...) at /usr/include/c++/13/bits/invoke.h:61
#3  0x0000aaaae1102e38 in std::_Function_handler<void (unsigned long), QuoteSession::QuoteSession(EventBus&, char const*)::{lambda(unsigned long)#1}>::_M_invoke(std::_Any_data const&, unsigned long&&) (__functor=..., __args#0=@0xffffd8491eb0: 4113306) at /usr/include/c++/13/bits/std_function.h:290
#4  0x0000aaaae110250c in std::function<void(unsigned long)>::operator() (this=0xaaab0c11a360, __args#0=4113306) at /usr/include/c++/13/bits/std_function.h:591
#5  0x0000aaaae1101d70 in EventBus::dispatch (this=0xffffd8491f58, channel=0xaaaae1104e40 "ticks", seq=4113306) at answers/sources/case_05/event_bus.cpp:43
#6  0x0000aaaae110195c in main () at answers/sources/case_05/event_bus.cpp:99
```

   读法：#0 回调体（盖章行）→ __invoke×2 → **#3 `_M_invoke`**（std::function 跳板）→ #4 `function::operator()` → #5 `dispatch`（案 05 的注册与触发都在这条链上）。`seq=4113306` 与自述"盘后晚到行情"同源。

2. si_addr = 闭包成员 = 崩前自述的缓冲基址，三证对账（真实输出）：

```text
$1 = (void *) 0xffff890cf010          ← p $_siginfo._sifields._sigfault.si_addr
0xaaab0c11a360:	0x0000ffff890cf010   ← x/1gx __closure（闭包唯一成员=被捕获的快照引用）
session: arena 262152 bytes mapped @0xffff890cf010 on channel 'ticks'   ← 崩前自述
```

   三个来源（core 故障地址、闭包内存、运行期自述）指向同一地址——回调摸的正是那块已释放的快照缓冲；262152 字节 ≥ 128KB 阈值 ⇒ 分配走 mmap、释放即 munmap。

3. `info proc mappings` 对账——该地址不在任何映射区间（22 行区间逐一核对，真实结果）：

```text
映射区间行数: 22
si_addr 0xffff890cf010 不在任何映射区间（OK）
```

4. stdout 时序——释放在前、派发在后（真实输出摘录）：

```text
session: closed, arena released
bus: after-hours compensation window opens
bus: dispatch 'depth' seq=4113306
depth: receipt sent for seq 4113306
bus: dispatch 'ticks' seq=4113306     ← 随后 SIGSEGV（depth 常驻订阅照常，ticks 回调触发即崩）
```

5. 确定性：容器内连续 3 次均 exit 139、core 落盘（536576 字节），BT_GREP（`event_bus\.cpp:[0-9]+` / `dispatch` / `_M_invoke`）逐条命中；mmap 路径保证释放后回调必崩，不赌 tcache运气。

**评分**：崩溃函数+行号 4 分；根因 3 分；修复 2 分；证据链 1 分
