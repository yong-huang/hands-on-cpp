# 02 · 线程生命周期与 RAII：从脱管悬垂到自动收尾

> 用三组坏改对照拆解线程生命周期：detach 让 worker 摸到已销毁的栈帧（TSan 抓伴生竞争、ASan 抓悬垂本体）、忘 join 让进程被 std::terminate 当场处决、join_guard 用 RAII 把三条退出路径全部兜住；末尾以实测数据给出线程创建成本与可创建数上限。读完能判断一个线程该 join、该 detach 还是该用 jthread，并能写出生命周期 RAII 兜底。

## Background

线程创建之后，谁来负责"等它干完活"？最原始的答案是手动管理：调用方记着在合适的时机 join（阻塞等待线程结束并回收），或者 detach（把线程与 std::thread 对象脱钩，从此不再等待）。

手动管理在三种情形下撞墙。其一，detach 之后没人再看管线程，若它还引用着宿主函数的栈变量，宿主一返回，这些变量就变成悬垂引用（指向已销毁内存的引用），worker 的每次访问都是未定义行为。

其二，忘了 join 也没 detach，joinable 状态的对象走析构，进程被 std::terminate 当场处决——不是警告，是处决。其三，即便每个出口都记得 join，提前 return 与抛异常的路径也会绕过手动 join。

RAII（Resource Acquisition Is Initialization，资源获取即初始化——把"清理"挂到对象析构上的惯用法）是这类问题的系统解：把线程装进一个析构时自动 join 的对象里，任何退出路径都逃不过清理。C++20 把这个惯用法标准化为 jthread。

## What

std::thread 的生命周期是三段状态机：构造后进入 joinable（可回收）态；join() 等待线程结束并回收，回退到不可回收态；detach() 脱管，对象与线程断开联系。在 joinable 态析构是标准明文规定的处决：调用 std::terminate，进程立即终止。

可以把线程想象成雇来干活的临时工：join 是"盯着他交活再办离职"，detach 是"人直接放养、从此查无此人"。但和放养员工不同的是，放养的线程手里可能还攥着你家的门牌号（栈变量引用），房子拆了他还会回来按门铃。

jthread（C++20）在 thread 上加了两样保险：析构时先 request_stop（请求取消）再 join，永不脱管；构造时自动携带 stop_token（协作式取消令牌，worker 轮询它决定何时收工）。

![std::thread 与 jthread 的生命周期状态机：joinable 态析构被处决，jthread 析构先请求取消再自动 join](images/thread_lifecycle.svg)

上图怎么读：三条泳道是 joinable 态的三条出路。01 手动收尾：join() 阻塞等待后干净退场；02 是推荐主路径，jthread 析构先 request_stop 再自动 join；03 失控结局从同一起点分叉——joinable 态析构直接指向处决，detach 通向悬垂引用。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/concurrency/02_thread_lifecycle/images/thread_lifecycle.html)
> （或本地打开 [`images/thread_lifecycle.html`](images/thread_lifecycle.html)）。

## When to Use

默认选 jthread：它覆盖了 std::thread 的全部场景，还免掉三类手动事故。需要 stop_token 取消、或写通用并发组件时，它是地基。

std::thread 仍有两个位置：与 C++20 之前的代码共存时只能用它；需要把线程交给别的机制全权管理（配合 detach 或移交所有权）时，它的"无保险"反而是可控的。

detach 并非一律禁止，但它有严格的前置条件：worker 不引用任何会先死的内存、不需要任何人等待它的结果、进程退出时它消失也无所谓（守护线场景）。三条缺一条，就应该 join 或改用 jthread。

| 选择 | 析构行为 | 适用 |
|---|---|---|
| `std::thread` + 手动 join | joinable 态析构 = terminate | C++20 之前、生命周期完全可控 |
| `std::thread` + join_guard | 析构自动 join | 需要兼容旧标准又要安全 |
| `std::jthread` | 先 request_stop 再 join | 默认选择，C++20 起可用 |
| `detach()` | 无析构责任 | 守护线：无共享、无需等待、退出即弃 |

## Quick Start

前置条件只有一条：Apple clang 自带 TSan/ASan（编译器附带的线程错误检测器与内存安全检测器，见项目 01），零安装。四组实验由主脚本串起，默认全跑：

```bash
./02_thread_lifecycle.sh all
```

节选四段关键输出：

```text
=====> [detach-2] 坏版本 ASan 实弹：纯悬垂访问（栈帧死后读取）由 stack-use-after-return 稳定检出
  ✅ ASan 检出 stack-use-after-return（detach 的致命后果），报告已存 logs/detach_bad_asan.log

=====> [terminate-1] 坏版本：joinable 线程析构 = std::terminate，进程当场处决
  ⚠️  libc++abi 打出 terminating——joinable 线程析构不做隐式 join，是直接处决
  ✅ std::terminate 复现，现场已存 logs/terminate_bad.log
...
=====> [cost-2] 线程创建成本基准：1 万次 create+join，结果记录进 logs/thread_cost.log
[cost] 10000 次 create+join 总耗时 134ms，单次 13.4µs
=====> [limit] 上限探测：挂起线程吃到 EAGAIN 或安全帽 4096，随后全员干净收尾
[limit] 达安全帽 4096 未触顶——本机上限 ≥ 4096
[limit] ✅ 4096 个线程已全部收尾
```

三处诚实预期：

- terminate-1 的进程异常退出是教学目标本身：SIGABRT（进程中止信号）就是 joinable 析构处决的现场，脚本用 `sh -c ... || true` 收敛退出码、保留现场
- detach-3 的 `-O2` 裸跑经常毫无异状——悬垂访问的崩与不崩取决于时序与内存布局，ASan 的稳定检出依赖 `detect_stack_use_after_return=1`（影子栈机制，把栈帧分配到可毒化的独立区域）
- 上限探测默认戴 4096 安全帽：没触顶只说明"上限 ≥ 4096"，不给出真实上限值

## How It Works

### detach 的悬垂时序与检测分工

坏版本的时序：worker 按引用捕获栈变量 `progress` → detach → 宿主函数 20ms 后返回，栈帧销毁 → worker 以 1ms 间隔继续读取这块内存约 280ms。两个检测器的分工是本实验的关键实测结论：

TSan 抓的是伴生竞争——宿主返回前主线程还在写 `progress`，worker 在读它，这对读写无同步，TSan 出 data race 报告（detach_trap.cpp:29）。

ASan 抓的是悬垂本体——开 `detect_stack_use_after_return=1` 后栈帧分配在"影子栈"上，返回即毒化，worker 返回后的第一次读取触发 stack-use-after-return。只开 TSan 看不到悬垂本体，只开 ASan 看不到竞争，两轮都要跑。

### joinable 析构为何是处决

标准（[thread.thread.class]/1：`~thread()` 若 joinable 则调用 std::terminate）这样设计的理由：隐式 join 会让调用方在毫不知情时阻塞数十毫秒甚至更久，隐式 detach 则制造无人看管的悬垂线程。

两个隐式行为都会掩盖调用方的疏忽，处决是把疏忽当场暴露。Quick Start 输出里 libc++abi（macOS 的 C++ 运行时库）的 terminating 行就是处决现场。

### join_guard：三条退出路径的兜底

```cpp
class join_guard {
public:
    explicit join_guard(std::thread& t) : t_(t) {}
    join_guard(const join_guard&)            = delete;  // 不可拷贝：guard 独占 join 责任
    join_guard& operator=(const join_guard&) = delete;
    ~join_guard() {
        if (t_.joinable()) t_.join();  // 正常返回、提前 return、异常栈展开都会经过
    }
private:
    std::thread& t_;
};
```

析构函数在三种情形下执行：作用域正常结束、提前 return、异常导致栈展开（异常逐层退出作用域时每层局部对象析构的机制）。修复版实测：3/3 条路径全部 join 成功，异常照常送达调用方——这是手动 join 做不到的。jthread 内置的正是这套逻辑加上 request_stop 前置。

### 成本与上限：实测数据

本机实测 1 万次 create+join 总耗时 134ms，单次 13.4µs——这是"每次任务都开新线程"的代价下限，高频任务应复用线程（项目 14 的主题）。

上限探测：4096 个挂起线程（每个默认栈约 512KB 虚拟内存，合计约 2GB 预留）全部创建成功且干净收尾，本机上限 ≥ 4096。worker 用 100ms 分片轮询 stop_token，收尾在毫秒级完成。

## Pitfalls & Q&A

**`sleep_for` 不可被 stop_token 打断。** 它没有取消参数，一睡到底。worker 若写 `sleep_for(10s)`，request_stop 后仍要等满 10 秒才退出。

解法是分片轮询：循环里 `sleep_for(100ms)` 并检查 `stop_requested()`（本实验 limit 探测的收尾即靠它做到毫秒级）。

**别指望 TSan 报悬垂本体。** TSan 的判定对象是"无同步的冲突读写对"；宿主返回后再无并发写方，悬垂读取就没有"冲突对"可言。悬垂的稳定检出属于 ASan 的 stack-use-after-return。两个工具各管一段，验收里都要跑。

**探测上限时 worker 不能长睡。** 本实验初版 worker 直接 `sleep_for(10s)`，4096 个线程的收尾被迫等满一个睡眠期。改分片轮询后，request_stop + join 在毫秒级完成。

**Q：4096 没触顶，上限到底由什么决定？** 由 OS 内核参数与虚拟内存共同决定：每线程需要栈（macOS 默认 512KB）与内核调度记录，先耗尽的一方给出上限。安全帽内的探测不给出真实值——把安全帽调大即可能拖垮机器，这个边界本身就是"上限探测"实验的一部分。

**Q：detach 真的可以用吗？** 可以，但只限守护线场景：无共享内存、无人等待结果、进程退出即弃（如日志刷盘器接到关闭信令后自灭）。本清单项目 15 的日志器最初版接近这个形态，最终版选择了可控的显式停机——detach 的便利换不来可验证的退出。
