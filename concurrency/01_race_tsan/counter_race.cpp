// 01 · 实验一：丢失更新（lost update）—— 双线程 ++ 同一计数器
// 用法: ./build/race_bad|race_fixed bad|fixed （由 01_race_tsan.sh 构建与调用）
//   bad   : 裸 int 被 2 个线程各 ++ 100000 次 —— 期望 200000，实际通常更少
//   fixed : std::atomic<int> 接管同一逻辑 —— 必等于 200000，断言兜底
//
// 为什么 ++ 会丢：counter++ 不是一条原子指令，编译器把它拆成
//   1) load  : 把 counter 从内存读进寄存器
//   2) add   : 寄存器 +1
//   3) store : 把新值写回内存
// 两个线程的这三步交错执行时，后写回的会覆盖先写回的（时序详见 README）。
#include <atomic>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

namespace {
constexpr int kThreads = 8;      // 8 线程保证重叠执行：2 线程时后者可能在前者结束后才启动
constexpr int kIters   = 100000;  // 每线程自增次数；并发度 × 次数越大，丢失越稳定
constexpr int kExpect  = kThreads * kIters;
}  // namespace

// ---- 坏版本：裸 int 承担跨线程计数，没有任何同步保护 ----
void run_bad() {
    int counter = 0;  // 故意裸用：共享数据的读与写之间没有任何同步机制
    {
        std::vector<std::jthread> threads;
        threads.reserve(kThreads);
        for (int t = 0; t < kThreads; ++t) {
            threads.emplace_back([&counter] {
                for (int i = 0; i < kIters; ++i) {
                    ++counter;  // 数据竞争！两线程同时 load 到同一个旧值，就会丢一次更新
                }
            });
        }
    }  // jthread 析构自动 join：这个花括号就是"等线程干完"的栅栏，读到的一定是终态
    std::printf("[bad]   期望 %d，实际 %d，丢失 %d 次（%.2f%%）\n",
                kExpect, counter, kExpect - counter,
                100.0 * (kExpect - counter) / kExpect);
    // 教学诚实：这一版是未定义行为，打印的数字只用于展示"每次都不同"
}

// ---- 修复版：atomic 把"load→add→store"变成一条不可穿插的读改写 ----
void run_fixed() {
    std::atomic<int> counter{0};  // RMW（read-modify-write）操作序列原子完成
    {
        std::vector<std::jthread> threads;
        threads.reserve(kThreads);
        for (int t = 0; t < kThreads; ++t) {
            threads.emplace_back([&counter] {
                for (int i = 0; i < kIters; ++i) {
                    ++counter;  // atomic 的 operator++ 展开为 fetch_add(1)，硬件级原子
                }
            });
        }
    }  // 同样的栅栏：join 完才做守恒检查
    // 守恒断言：一次都不许丢。这正是清单里"验收标准 = 可执行断言"的样子
    if (counter.load() != kExpect) {
        std::printf("[fixed] ❌ 期望 %d，实际 %d —— 修复失败！\n", kExpect, counter.load());
        std::exit(1);  // 安全：此时线程已全部 join，不存在被腰斩的线程
    }
    std::printf("[fixed] ✅ 期望 %d，实际 %d —— 计数守恒\n", kExpect, counter.load());
}

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "bad";
    if (mode == "bad")   { run_bad();   return 0; }
    if (mode == "fixed") { run_fixed(); return 0; }
    std::printf("用法: %s bad|fixed\n", argv[0]);
    return 2;
}
