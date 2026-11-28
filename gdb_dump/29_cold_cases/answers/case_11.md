# 案 11 · 爬虫池（crawler_pool）

**现象**：exit 134（SIGABRT）；stderr 横幅：

```text
terminate called after throwing an instance of 'std::runtime_error'
  what():  CRAWL-9017 robots refuse site=research-walls-19 depth=2
```

**四要素**：
- 崩溃函数：`crawl_worker`（worker 线程，经 `__cxa_throw → std::terminate → abort` 链终止）
- 案发行号：`crawler_pool.cpp:34`（throw 语句）
- 根因：深度站点的 robots 校验失败在 worker 线程里抛出 `runtime_error`，线程函数体及启动链上没有任何 catch——异常**不能跨线程**传播，线程边界直达 terminate
- 修复建议：worker 函数体整体包 try/catch，按策略降级（记录失败站点、跳过或重试），不让异常逃出线程入口

**证据链**（评分点）：
1. bt（崩溃线程 = 肇事 worker）：`gdb -q -batch -ex 'bt 14' crawler_pool core`：

```text
#3  __GI_abort () at ./stdlib/abort.c:79
#4  __gnu_cxx::__verbose_terminate_handler() () from libstdc++.so.6
#6  std::terminate() () from libstdc++.so.6
#7  __cxa_throw () from libstdc++.so.6
#8  (anonymous namespace)::crawl_worker (arg=...) at crawler_pool.cpp:34   ← throw 行
#9  start_thread (arg=...) at ./nptl/pthread_create.c:447
#10 thread_start () at ../sysdeps/unix/sysv/linux/aarch64/clone.S:79
```

   读法：#7 与 #8 相邻（未捕获异常的链在 throw 点就终止，同 15 号项目）；#9/#10 是线程入口链——证明崩溃发生在线程栈上。
2. 全景指认：`gdb -batch -ex 'thread apply all bt 6'`——肇事线程的 bt 顶是 terminate 链；主线程停在 `pthread_join`（"路过型"）；两个健康 worker 停在 `usleep/nanosleep`（对照）。`info threads` 的 `*` 标记即肇事线程 LWP。
3. stderr 的 what() 原文给出业务上下文（site=research-walls-19 depth=2），与 bt 回溯的 throw 行互相印证。

**评分**：崩溃函数 + 行号 4 分；根因 3 分（须点出"异常不跨线程"）；修复 2 分；证据链 1 分
