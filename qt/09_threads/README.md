# 09 · 后台任务与多线程：批量图片处理器

> 用一个批量缩放器把"后台干活、前台不卡"跑通：QtConcurrent 并发处理 10 张
> 图、QFutureWatcher 回主线程刷新进度条、中途取消与 UI 响应探针。
> 完成后你能画出一次跨线程调用的完整往返，并知道取消为什么"压并发才测得出"。

## Background

界面线程跑重活，窗口立刻"未响应"：点击不动、进度条不走，系统甚至弹窗问
要不要强退。原因是 Qt 的界面刷新、鼠标键盘全靠主线程事件循环，主线程被
计算占住，事件排着队进不来。

正确做法是把计算丢给线程池：QThread::idealThreadCount() 个工作线程并行
处理，主线程只管显示；后台完成后经信号回主线程更新界面。本实验做一个
批量图片缩放器，把"入池—处理—回传—取消"四件事全部实测。

## What

QtConcurrent::map 把一个函数并行套用到容器每个元素（自动分派到线程池），
返回 QFuture（代表"还没完成的计算"）。QFutureWatcher 盯着 QFuture，进度
与完成信号在主线程触发，槽里安全地刷界面。

线程亲缘（thread affinity，QObject 与其所属线程的绑定关系：GUI 类只能在
主线程碰，后台计算只碰数据）是纪律核心。

心智模型：可以把线程池想成后厨——主窗口是前厅点单，菜单拆盘（map）后
分给各位厨师并行做；成品叫号（信号）回前厅上桌。但和后厨不同的是：
已下锅的菜叫不停（在途任务不受取消控制），只有还没开工的盘才看旗标。

![批量缩放的跨线程旅程：入池、处理、回主线程](images/threads.svg)

上图怎么读：主路径"startBatch 入池 → 开工查旗标 → 缩放并记录线程指针 →
完成计数信号回主线程 → 进度条全亮"；取消是处理环节的分支，不是独立出口。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/qt/09_threads/images/threads.html)
> （或本地打开 [`images/threads.html`](images/threads.html)）。

## When to Use

后台任务适合"主线程不该等"的计算：批量文件转换、图片处理、网络轮询的
解析、大文本扫描。界面刷新、按钮响应这类"毫秒级就要反馈"的事永远留在
主线程。并发手段选型：

| 手段 | 形态 | 什么时候选它 |
|:---|:---|:---|
| QtConcurrent::map | 线程池并行套函数（本实验） | 批量同类小任务 |
| Worker + moveToThread | 专职线程跑事件队列 | 长驻后台服务（串口/轮询） |
| 裸 QThread 子类 | 自管 run 循环 | 特殊调度需求（ QtConcurrent 覆盖不了时） |

## Quick Start

前置条件：与实验 01 相同，另需 Qt 的 Concurrent 模块（brew Qt 自带）。
所有命令在本目录执行。

**第一步：配置并构建**，命令 `./threads.sh apply`（节选）：

```text
[100%] Built target test_threads
  ✅ 生成 build/test_threads 与 build/threads_demo
```

**第二步：验收测试 + demo 运行**，命令 `./threads.sh observe`（节选）：

```text
PASS   : ThreadsTest::workers_run_off_main_thread()
PASS   : ThreadsTest::finished_slot_runs_on_main_thread()
QDEBUG : ThreadsTest::cancel_and_ui_responsiveness() cancel: processed=6/10
Totals: 5 passed, 0 failed, 0 skipped, 0 blacklisted, 525ms
...
assert: processed=10 offMain=1 allDone=1
  ✅ 截图落盘 logs/threads.png（pixelWidth:=420 pixelHeight:=362 ）
```

三条验收各管一件事：处理线程指针全部 ≠ 主线程、finished 通知槽准确落在
主线程、压并发到 2 线程后取消实测跳过 4 张（processed=6/10）。demo 目检
`open logs/threads.png` 十根进度条全亮、状态"全部完成"。

## How It Works

**线程指针是验收证据。** 每张图开工前 `QThread::currentThread()` 记进
ThreadRecorder（互斥锁保护——互斥锁（mutex）是同一时刻只放行一个线程的
锁；多线程同时往一份列表追加会写坏数据，加锁后排队写入）。

记录值与主线程指针逐一比对——"确实在别的线程跑"从口头承诺变成断言；
finished 槽里再记一次，证明通知准确落回主线程。

**回主线程的机制。** QFutureWatcher 在主线程创建，其 finished/
progressValueChanged 信号与主线程槽自动排队投递——后台完成事件进主线程
事件队列，槽在主线程执行。所以槽里刷进度条、改标题全部安全；这也是
"GUI 类只在主线程碰"能守住的机制基础。

**取消是"跳过"不是"掐断"。** 取消旗标（主线程与后台线程共享的布尔标志：
点"取消"按钮或调 requestCancel() 时置为 true）在每个元素开工前检查——
已开工的在途任务无法中断，跑完为止。

实测取消窗口由线程池并发度决定：默认并发下 10 张同时开工，取消必然全处理
完；把池压到 2 线程、每张放慢 40ms，120ms 时取消才能拦下后 4 张。测取消
前先想并发度。

**测试的自旋等待。** waitForFinished 会阻塞主线程事件循环（queued 信号
无法投递，测试可能卡死）；改用 `while(!done) QTest::qWait(20)` 自旋——
主线程活着，信号照常派发，超时上限兜底。

## Pitfalls & Q&A

- **现象：const 成员函数里 QMutexLocker 报 "'this' argument ... not
  marked const"**。原因：const 方法也要加锁，但 m_mutex 不允许被 const
  调用。解法：声明成 `mutable QMutex`（锁状态不属于对象的逻辑常量性）。
- **现象：成员函数里调全局同名函数，编译器报参数不匹配**。原因：成员名
  遮蔽了外层名字，`startBatch(...)` 解析到了成员自己。解法：`::startBatch`
  显式全局限定。
- **现象：进度条走满后测试仍判未完成**。原因：把 progressValueChanged 的
  参数当行号（它是"已完成张数"计数）。解法：按计数填亮前 v 根条，或在
  finished 里兜底全亮。

**Q1：worker 里为什么不能直接 new QMessageBox？** QMessageBox 是 QWidget，
Qt 规定 GUI 类只在主线程构造与操作；后台线程碰它轻则警告重则崩溃。后台
只产数据，展示一律发信号回主线程。

**Q2：map 和逐个 QtConcurrent::run 差在哪？** map 按容器自动分派与汇总
进度，一次 future 管全局；run 是单任务一调，批量还得自己排队汇总。批量
同类处理选 map。

**Q3：取消后 QFuture 里是什么状态？** 本实验用"自跳过"口径：future 正常
结束，被跳过的元素保持原样，状态不是 cancelled。要 Qt 原生取消语义用
QFuture::cancel()（配合可中断的并发算法）。

**Q4：怎么确认慢在后台而不是主线程？** 本实验的探针法：后台跑着时主线程
调 probe() 槽并立即断言执行——主线程能即时响应，就证明计算没占它。
