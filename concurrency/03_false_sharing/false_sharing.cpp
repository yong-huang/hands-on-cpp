// 03 · 伪共享复现与消除 —— 同一条缓存行上的"隐形共享"
// 用法: ./build/fs bench|tsan [iters] （由 03_false_sharing.sh 构建与调用）
//   bench : 三版对比基准（同缓存行 / alignas(64) 隔离 / 线程本地累加）
//   tsan  : 小规模正确性轮（TSan 下三版零告警——伪共享不是数据竞争）
//
// 核心机制：伪共享（false sharing）不是数据竞争。4 个线程写 4 个"不同"的
// 计数器，但它们挤在同一条 64B 缓存行（cache line，CPU 与内存之间搬运数据的
// 最小单位）里——硬件层面整条行才是共享单位，每个核心写自己的字节也要先
// 把这条行从别的核心手里夺过来（MESI 的 RFO 往返），一秒几百万次互踢。
//
// 为什么用 atomic relaxed 而不是裸 int：-O2 会把裸 int 累加提升进寄存器、
// 循环结束才写回一次——伪共享直接"假消失"，基准测了个寂寞。relaxed 原子的
// fetch_add 每次都是真 RMW（read-modify-write），且在 arm64 上是单指令
// LDADD，无内存序负担，最贴近真实计数场景。
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

using Clock = std::chrono::steady_clock;

namespace {
constexpr int kThreads = 4;  // 4 线程各自累加自己的计数器
constexpr int kRounds  = 7;  // 基准轮数（取中位数，去预热与毛刺）
}  // namespace

// ---- 三种内存布局 ----
struct PackedCounter {              // 版本一（坏）：4 个对象紧挨着，同一条缓存行
    std::atomic<long> v{0};
};
static_assert(sizeof(PackedCounter) == 8, "packed 版必须紧密排列");

struct alignas(64) PaddedCounter {  // 版本二（修）：alignas(64) 强制独占一条缓存行
    std::atomic<long> v{0};
    char pad[56];                   // 显式填满 64B，读代码的人一眼看到"这是故意的"
};

// ---- 单轮计时：threads 份 lambda 各自累加 iters 次 ----
template <typename F>
long run_round(F&& make_worker, long iters) {
    auto t0 = Clock::now();
    {
        std::vector<std::jthread> threads;
        threads.reserve(kThreads);
        for (int i = 0; i < kThreads; ++i) {
            threads.emplace_back(make_worker(i, iters));
        }
    }  // jthread 析构即 join：这个花括号必须在计时结束前——计时要包含"等所有人干完"。
       // （return 表达式会在局部对象析构之前求值，把计时写进 return 就漏掉了 join 时间）
    return static_cast<long>(
        std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t0).count());
}

// ---- 中位数：多轮取中间值，预热轮与毛刺轮都不影响结论 ----
long median(std::vector<long>& xs) {
    std::sort(xs.begin(), xs.end());
    return xs[xs.size() / 2];
}

int run_bench(long iters) {
    // 版本一：packed —— 同一条缓存行，一致性协议互踢
    std::vector<long> t_packed;
    for (int r = 0; r < kRounds; ++r) {
        PackedCounter counters[kThreads];
        t_packed.push_back(run_round(
            [&](int i, long n) {
                return [c = &counters[i].v, n] {
                    for (long k = 0; k < n; ++k) c->fetch_add(1, std::memory_order_relaxed);
                };
            },
            iters));
    }

    // 版本二：padded —— alignas(64) 每个计数器独占一条缓存行
    std::vector<long> t_padded;
    for (int r = 0; r < kRounds; ++r) {
        PaddedCounter counters[kThreads];
        t_padded.push_back(run_round(
            [&](int i, long n) {
                return [c = &counters[i].v, n] {
                    for (long k = 0; k < n; ++k) c->fetch_add(1, std::memory_order_relaxed);
                };
            },
            iters));
    }

    // 版本三：local —— 干脆不共享：线程本地累加，结尾合并一次
    std::vector<long> t_local;
    for (int r = 0; r < kRounds; ++r) {
        PackedCounter counters[kThreads];
        t_local.push_back(run_round(
            [&](int i, long n) {
                return [c = &counters[i].v, n] {
                    long local = 0;  // 寄存器里转，零缓存行流量
                    for (long k = 0; k < n; ++k) {
                        ++local;
                        asm volatile("" : "+r"(local));  // 编译器屏障：不产生任何指令，
                        // 只告诉编译器"local 可能被改过"——禁止把整个循环折叠成 local = n
                    }
                    c->fetch_add(local, std::memory_order_relaxed);  // 只共享一次
                };
            },
            iters));
    }

    long mp = median(t_packed), md = median(t_padded), ml = median(t_local);
    std::printf("[bench] packed 中位 %ldms（%d 轮）padded 中位 %ldms local 中位 %ldms\n",
                mp, kRounds, md, ml);
    if (md == 0) {
        std::printf("[bench] ❌ padded 耗时为 0ms，加大 iters 重跑\n");
        return 1;
    }
    double ratio = static_cast<double>(mp) / static_cast<double>(md);
    std::printf("[ratio] packed/padded = %.2f（验收 ≥1.50），padded/local = %.2f\n",
                ratio, md == 0 ? 0.0 : static_cast<double>(ml) / static_cast<double>(md));
    // 验收断言：消除伪共享后必须显著加速（清单验收标准），失败即打回
    if (ratio < 1.5) {
        std::printf("[ratio] ❌ 未达 1.5——机器波动或 iters 偏小，加大 iters 重跑\n");
        return 1;
    }
    return 0;
}

// ---- 正确性轮：三版守恒断言 + TSan 零告警（小规模） ----
int run_tsan(long iters) {
    PackedCounter packed[kThreads];
    PaddedCounter padded[kThreads];
    PackedCounter local[kThreads];
    std::vector<std::jthread> threads;
    for (int i = 0; i < kThreads; ++i) {
        threads.emplace_back([&, i] {
            for (long k = 0; k < iters; ++k) {
                packed[i].v.fetch_add(1, std::memory_order_relaxed);
                padded[i].v.fetch_add(1, std::memory_order_relaxed);
                ++local[i].v;  // 裸 ++ 在 atomic 上同样是原子 RMW
            }
        });
    }
    threads.clear();  // jthread 析构自动 join
    const long expect = iters;
    if (packed[0].v.load() != expect || padded[0].v.load() != expect ||
        local[0].v.load() != expect) {
        std::printf("[tsan] ❌ 守恒失败：packed=%ld padded=%ld local=%ld（应各 %ld）\n",
                    packed[0].v.load(), padded[0].v.load(), local[0].v.load(), expect);
        return 1;
    }
    std::printf("[tsan] ✅ 三版各 %ld 次累加守恒成立（TSan 下运行）\n", expect);
    return 0;
}

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "bench";
    const long iters = argc > 2 ? std::atoll(argv[2]) : 20000000L;
    if (mode == "bench") return run_bench(iters);
    if (mode == "tsan")  return run_tsan(iters);
    std::printf("用法: %s bench|tsan [iters]\n", argv[0]);
    return 2;
}
