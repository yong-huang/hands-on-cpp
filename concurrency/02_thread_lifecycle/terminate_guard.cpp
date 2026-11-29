// 02 · 实验二：忘记 join 的代价与 RAII ensure-join guard
// 用法: ./build/tg_bad|tg_fixed bad|fixed （由 02_thread_lifecycle.sh 构建与调用）
//   bad   : joinable 的 std::thread 走到析构 → std::terminate → 进程 SIGABRT
//           （C++ 标准规定：joinable 线程析构是直接处决，不是隐式 join）
//   fixed : 手写 join_guard——析构时若仍 joinable 就 join。提前 return、
//           抛异常、正常结束三条路径全部覆盖，这是手动 join 做不到的
//
// 这就是 jthread 存在的理由：jthread 析构 = request_stop + join，即内置 guard。
#include <cstdio>
#include <stdexcept>
#include <string>
#include <thread>
#include <chrono>

using namespace std::chrono_literals;

namespace {
constexpr int kWorkerMs = 150;  // worker 干活的时长（毫秒）

// ---- RAII ensure-join guard：作用域结束必须 join，谁也逃不掉 ----
class join_guard {
public:
    explicit join_guard(std::thread& t) : t_(t) {}
    join_guard(const join_guard&)            = delete;
    join_guard& operator=(const join_guard&) = delete;
    ~join_guard() {
        if (t_.joinable()) {
            t_.join();  // 正常返回、提前 return、栈展开（异常）都会经过这里
        }
    }

private:
    std::thread& t_;
};

int g_joined = 0;  // 统计实际 join 次数（worker 退出时不再增减，main 里安全读）
}  // namespace

// ---- 坏版本：作用域结束瞬间被处决 ----
void run_bad() {
    std::printf("[bad]   worker 启动，主线程立即离开作用域\n");
    {
        std::thread worker([] {
            std::this_thread::sleep_for(std::chrono::milliseconds(kWorkerMs));
            std::printf("[bad]   worker：我还没干完活……\n");
        });
        // 故意不 join、不 detach——joinable 线程析构 = std::terminate
    }
    std::printf("[bad]   这行永远打不出来\n");
}

// ---- 修复版：join_guard 护航三条路径 ----
void spawn_joined(int path) {
    std::thread worker([] {
        std::this_thread::sleep_for(std::chrono::milliseconds(kWorkerMs));
        ++g_joined;
    });
    join_guard guard(worker);
    if (path == 1) return;        // 路径一：提前 return——guard 析构兜底 join
    if (path == 2) throw std::runtime_error("提前抛异常");  // 路径二：栈展开时 guard 析构兜底
    // 路径三：正常走到底
}

void run_fixed() {
    int caught = 0;
    spawn_joined(0);  // 正常路径
    spawn_joined(1);  // 提前 return 路径
    try {
        spawn_joined(2);  // 异常路径：异常在栈展开期间被 guard 化解
    } catch (const std::runtime_error&) {
        ++caught;
    }
    // 三重断言：三条路径全部 join 成功 + 异常正常送达调用方
    if (g_joined != 3 || caught != 1) {
        std::printf("[fixed] ❌ joined=%d caught=%d —— guard 失效！\n", g_joined, caught);
        std::exit(1);  // 安全：三条路径的线程此刻均已 join
    }
    std::printf("[fixed] ✅ 3/3 条路径全部 join，异常正常送达（caught=%d）\n", caught);
}

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "bad";
    if (mode == "bad")   { run_bad();   return 0; }
    if (mode == "fixed") { run_fixed(); return 0; }
    std::printf("用法: %s bad|fixed\n", argv[0]);
    return 2;
}
