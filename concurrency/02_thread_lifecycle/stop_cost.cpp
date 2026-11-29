// 02 · 实验三：stop_token 响应速度 / 线程创建成本 / 可创建数上限
// 用法: ./build/stop_cost stop|cost|limit （由 02_thread_lifecycle.sh 构建与调用）
//   stop  : jthread + stop_token 的取消响应时间（验收断言 < 100ms）
//   cost  : 1 万次线程创建+join 的总耗时与单次成本（基准，每次运行记录）
//   limit : 单进程可创建线程数上限探测（摸到 EAGAIN 或安全帽 4096 为止，
//           随后 request_stop 全员收尾——探测过程本身要能干净退出）
#include <chrono>
#include <cstdio>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

namespace {
constexpr int kCostRuns      = 10000;   // 基准：创建+join 次数
constexpr int kLimitCap      = 4096;    // 上限探测安全帽：0 太冒险，超过会拖垮机器
constexpr auto kStopWait     = 100ms;   // stop_token 响应时间的验收上限
}  // namespace

// ---- 取消响应：request_stop 到 worker 真正退出要多久 ----
int do_stop() {
    std::jthread worker([](std::stop_token st) {
        while (!st.stop_requested()) {
            std::this_thread::sleep_for(2ms);  // 模拟周期性工作，轮询取消标志
        }
    });
    auto t0 = std::chrono::steady_clock::now();
    worker.request_stop();  // 显式请求取消（析构也会做这件事，这里显式做为了测量）
    worker.join();
    auto cost = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - t0);
    // 断言：取消请求在 100ms 内被响应（实际通常在一个 sleep 周期内，~2ms）
    if (cost > kStopWait) {
        std::printf("[stop] ❌ 响应 %lldms > %lldms 上限\n",
                    static_cast<long long>(cost.count()),
                    static_cast<long long>(kStopWait.count()));
        return 1;
    }
    std::printf("[stop] ✅ 取消响应 %lldms（上限 %lldms）\n",
                static_cast<long long>(cost.count()),
                static_cast<long long>(kStopWait.count()));
    return 0;
}

// ---- 创建成本：1 万次 create+join ----
int do_cost() {
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < kCostRuns; ++i) {
        std::thread t([] { /* 空活：只测创建与回收本身的成本 */ });
        t.join();
    }
    auto total = std::chrono::duration_cast<std::chrono::milliseconds>(
                     std::chrono::steady_clock::now() - t0);
    double per_us = total.count() * 1000.0 / kCostRuns;  // 单次微秒
    std::printf("[cost] %d 次 create+join 总耗时 %lldms，单次 %.1fµs\n",
                kCostRuns, static_cast<long long>(total.count()), per_us);
    // 断言：单次成本 < 500µs。正常 30~100µs；暴涨说明系统过载或测量失真
    if (per_us >= 500.0) {
        std::printf("[cost] ❌ 单次成本异常（>500µs），先排查系统负载\n");
        return 1;
    }
    std::printf("[cost] ✅ 成本正常——线程创建是十微秒级开销（本机实测 %.1fµs），做高频任务要靠线程池复用\n", per_us);
    return 0;
}

// ---- 上限探测：jthread 挂起等取消，创建到摸顶，随后全员干净收尾 ----
int do_limit() {
    std::vector<std::jthread> pool;
    pool.reserve(kLimitCap);
    std::system_error hit{std::error_code(), ""};  // 记录撞顶异常
    for (int i = 0; i < kLimitCap; ++i) {
        try {
            pool.emplace_back([](std::stop_token st) {
                // 分片轮询取消：sleep_for 不可被打断，长睡会让收尾等满整个睡眠期
                while (!st.stop_requested()) {
                    std::this_thread::sleep_for(100ms);
                }
            });
        } catch (const std::system_error& e) {
            hit = e;  // resource_unavailable_try_again：OS 拒绝再给线程
            break;
        }
    }
    int observed = static_cast<int>(pool.size());
    if (hit.code().value() != 0) {
        std::printf("[limit] 实测上限 %d 个线程（OS 报错: %s）\n",
                    observed, hit.code().message().c_str());
    } else {
        std::printf("[limit] 达安全帽 %d 未触顶——本机上限 ≥ %d\n", kLimitCap, observed);
    }
    std::printf("[limit] 每线程默认栈 ~512KB 虚拟内存，%d 个 = ~%dMB 虚拟预留\n",
                observed, observed / 2);
    for (auto& t : pool) {
        t.request_stop();  // 先全员请求取消
    }
    // 析构自动 join：探测过程自己必须干净退出，不留下任何脱管线程
    pool.clear();
    std::printf("[limit] ✅ %d 个线程已全部收尾\n", observed);
    return 0;
}

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "stop";
    if (mode == "stop")  return do_stop();
    if (mode == "cost")  return do_cost();
    if (mode == "limit") return do_limit();
    std::printf("用法: %s stop|cost|limit\n", argv[0]);
    return 2;
}
