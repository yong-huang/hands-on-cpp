# 案 12 · 转账账本（ledger_transfer）

**现象**：exit 134（SIGABRT，watchdog 超时拍照）；stderr：

```text
[worker A] 持有账本 A，申请账本 B
[worker B] 持有账本 B，申请账本 A
[watchdog] LEDGER-2412 批量转账 3s 未完成，冻结现场
```

**四要素**：
- 崩溃函数：`watchdog`（abort 由它发起；病灶在 `worker_transfer_a` / `worker_transfer_b`）
- 案发行号：`ledger_transfer.c:24`（worker_a 申请账本 B）与 `:38`（worker_b 申请账本 A）——互等点
- 根因：AB-BA 加锁顺序相反——worker_a 持 A 等 B、worker_b 持 B 等 A，互等永不满足；死锁本身不产生信号，3 秒 watchdog abort 后才有 core
- 修复建议：全局统一加锁顺序（都先 A 后 B）；或一次原子锁多把（`std::scoped_lock`/pthread_mutex 按序 try-lock 回退）；watchdog 上报保留

**证据链**（评分点）：
1. 全景：`gdb -q -batch -ex 'thread apply all bt 6' ledger_transfer core`——两个 worker 分别停在锁申请上：

```text
Thread 2 (LWP 19):
#3  ___pthread_mutex_lock (mutex=... <mtx_b>) at ./nptl/pthread_mutex_lock.c:93
#4  worker_transfer_a (arg=0x0) at ledger_transfer.c:24          ← 持 A 等 B
Thread 4 (LWP 20):
#2  lll_mutex_lock_optimized (mutex=... <mtx_a>) at ./nptl/pthread_mutex_lock.c:48
#4  worker_transfer_b (arg=0x0) at ledger_transfer.c:38          ← 持 B 等 A
Thread 1 (LWP 21):
#4  watchdog (arg=0x0) at ledger_transfer.c:55                   ← abort 拍照者
```

2. 锁持有者指认：`p ((pthread_mutex_t*)&mtx_a)->__data.__owner` → `19`；`p ((pthread_mutex_t*)&mtx_b)->__data.__owner` → `20`——A 的持有者 LWP19 正是 worker_b 在等的那个（对照 bt：worker_a=LWP19 等 mtx_b，而 mtx_b 的 owner=20=worker_b）——互等闭环成立。
3. 互等关系图（ASCII）：

```text
worker_a (LWP19) ──持有──> mtx_a ──<等── worker_b (LWP20)
worker_a (LWP19) ──等──> mtx_b <──持有── worker_b (LWP20)
```

4. 时序佐证：stdout 自述"持有账本 A，申请账本 B / 持有账本 B，申请账本 A"在 watchdog 消息前成对出现；stderr 的 LEDGER-2412 与 bt 的 watchdog:55 互相印证。

**评分**：崩溃函数 + 行号 4 分（两处互等点 + watchdog 拍照者）；根因 3 分（点出 AB-BA 与"死锁无信号、abort 才有 core"）；修复 2 分；证据链 1 分（__owner 或互等 bt 任一即算）
