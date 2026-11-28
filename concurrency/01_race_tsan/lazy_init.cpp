// 01 · 实验三：未同步的惰性初始化 —— 两个线程同时"第一次看到 nullptr"
// 用法: ./build/lazy_bad|lazy_fixed bad|fixed （由 01_race_tsan.sh 构建与调用）
//   bad   : 共享指针 if (g_cfg == nullptr) g_cfg = new Config{...}; —— 判断与赋值
//           都是普通读写，两个线程可能各构造一份（new 两次），TSan 报指针竞争
//   fixed : std::call_once 保证初始化体恰好执行一次（内部基于原子标志 + 内存序）
//
// 这类竞态的隐蔽点：最坏情形不只是"构造两次"浪费资源，而是别的线程
// 看到的是"写了一半"的指针/对象——读侧读到的字段值完全不可预期。
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {
constexpr int kThreads = 4;
constexpr int kTimeout = 42;  // 配置字段的约定值：每个线程都应读到它
}  // namespace

struct Config {
    int timeout_ms;
    int retries;
};

// ---- 坏版本：裸指针 + 裸构造计数 ----
Config* g_cfg    = nullptr;  // 共享全局指针：坏版本对它的读写毫无保护
int     g_builds = 0;        // 记录 Config 被构造了几次（坏版本下可能 >1）

void run_bad() {
    std::vector<int> results(kThreads, -1);  // 各线程读到的 timeout_ms
    {
        std::vector<std::jthread> threads;
        threads.reserve(kThreads);
        for (int t = 0; t < kThreads; ++t) {
            threads.emplace_back([t, &results] {
                if (g_cfg == nullptr) {               // 检查：两个线程可能同时看到 nullptr
                    ++g_builds;                       // 无同步的计数（TSan 会再报一处竞争）
                    g_cfg = new Config{kTimeout, 3};  // 行动：互相覆盖，前一份 new 泄漏
                }
                results[t] = g_cfg->timeout_ms;       // 读侧：指针可能正被另一个线程改写
            });
        }
    }  // jthread 析构自动 join：栅栏在结算之前
    int wrong = 0;
    for (int v : results) {
        if (v != kTimeout) ++wrong;
    }
    std::printf("[bad]   构造了 %d 次（应为 1），读到错误值 %d 个；指针值 %p\n",
                g_builds, wrong, static_cast<void*>(g_cfg));
    // 教学诚实：这一版是未定义行为，打印什么都不能当作"正确输出"（new 泄漏也一样）
}

// ---- 修复版：call_once —— 初始化体全进程恰好一次，其余线程等它完成 ----
std::once_flag g_once;  // 配对 call_once 的门闩：内部是原子标志，此处不展开

void run_fixed() {
    std::vector<int> results(kThreads, -1);
    {
        std::vector<std::jthread> threads;
        threads.reserve(kThreads);
        for (int t = 0; t < kThreads; ++t) {
            threads.emplace_back([t, &results] {
                std::call_once(g_once, [] {
                    ++g_builds;
                    g_cfg = new Config{kTimeout, 3};
                });
                results[t] = g_cfg->timeout_ms;  // call_once 返回时初始化必已完成
            });
        }
    }  // 同样的栅栏：join 完才做守恒检查
    int wrong = 0;
    for (int v : results) {
        if (v != kTimeout) ++wrong;
    }
    // 三重断言：构造恰好一次、所有线程读到约定值。任一不满足即修复失败
    if (g_builds != 1 || wrong != 0) {
        std::printf("[fixed] ❌ builds=%d wrong=%d —— 修复失败！\n", g_builds, wrong);
        std::exit(1);  // 安全：此时线程已全部 join，不存在被腰斩的线程
    }
    std::printf("[fixed] ✅ 构造 1 次，%d 个线程全部读到 %d\n", kThreads, kTimeout);
}

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "bad";
    if (mode == "bad")   { run_bad();   return 0; }
    if (mode == "fixed") { run_fixed(); return 0; }
    std::printf("用法: %s bad|fixed\n", argv[0]);
    return 2;
}
