// 01 · 实验二：check-then-act —— 检查与行动之间的窗口
// 用法: ./build/torn_bad|torn_fixed bad|fixed （由 01_race_tsan.sh 构建与调用）
//   bad   : 8 个线程并发从 1000 余额里抢提现，检查（if balance>0）与行动（--balance）
//           之间存在窗口：两个线程可能同时通过检查，把余额提穿 0（超卖）
//   fixed : std::mutex 把"检查+行动"包成一个临界区，成功次数恰好 1000，余额恰好 0
//
// 心智模型：`if (balance > 0) --balance;` 是两步动作，不是一步。
// TSan 对这类竞态同样报警——判断依据（load）与依据之上的动作（store）之间
// 没有任何同步机制把它们焊成一体。
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {
constexpr int kThreads  = 8;
constexpr int kTries    = 500;   // 每线程尝试提现次数（余额不够时本次放弃）
constexpr int kBalance0 = 1000;  // 初始余额，也是全局允许的成功提现总额
}  // namespace

// ---- 坏版本：检查与行动裸奔 ----
void run_bad() {
    int balance = kBalance0;  // 共享余额：判断依据与动作对象是同一块内存
    int served  = 0;          // 全局成功提现次数（累加处也无同步，留给 TSan 抓）
    {
        std::vector<std::jthread> threads;
        threads.reserve(kThreads);
        for (int t = 0; t < kThreads; ++t) {
            threads.emplace_back([&balance, &served] {
                int local_ok = 0;  // 线程私有的计数器：不共享，无竞争
                for (int i = 0; i < kTries; ++i) {
                    if (balance > 0) {  // 检查：读到的可能是别人还没写回的旧值
                        --balance;      // 行动：检查通过≠此刻仍成立，窗口就在这两行之间
                        ++local_ok;
                    }
                }
                // 坏版本故意把计数也裸写回共享变量：让 TSan 多报一处竞争（累加同样是 RMW）
                served += local_ok;
            });
        }
    }  // jthread 析构自动 join：栅栏在结算之前，打印的是确定终态（尽管它是错错的终态）
    std::printf("[bad]   提现成功 %d 次（额度 %d，超卖 %d），余额 %d\n",
                served, kBalance0, served - kBalance0, balance);
    // 教学诚实：served/balance 都经历了数据竞争，这里的数字本身就是未定义行为的产物
}

// ---- 修复版：mutex 把"检查+行动"焊成一个不可穿插的临界区 ----
void run_fixed() {
    int balance = kBalance0;
    int served  = 0;
    std::mutex mtx;  // 互斥量：同一时刻只允许一个线程进入下面的 if(--{}) 区域
    {
        std::vector<std::jthread> threads;
        threads.reserve(kThreads);
        for (int t = 0; t < kThreads; ++t) {
            threads.emplace_back([&balance, &served, &mtx] {
                int local_ok = 0;
                for (int i = 0; i < kTries; ++i) {
                    std::lock_guard<std::mutex> lock(mtx);  // RAII 上锁：作用域结束自动解锁
                    if (balance > 0) {
                        --balance;
                        ++local_ok;
                    }
                }
                std::lock_guard<std::mutex> lock(mtx);  // 累加进临界区：主线程稍后要读它
                served += local_ok;
            });
        }
    }  // 同样的栅栏：join 完才做守恒检查
    // 双断言：成功次数守恒 + 余额恰好打空。任一不满足即修复失败
    if (served != kBalance0 || balance != 0) {
        std::printf("[fixed] ❌ served=%d balance=%d —— 应为 served=%d balance=0\n",
                    served, balance, kBalance0);
        std::exit(1);  // 安全：此时线程已全部 join，不存在被腰斩的线程
    }
    std::printf("[fixed] ✅ 提现成功 %d 次，余额 %d —— 守恒成立\n", served, balance);
}

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "bad";
    if (mode == "bad")   { run_bad();   return 0; }
    if (mode == "fixed") { run_fixed(); return 0; }
    std::printf("用法: %s bad|fixed\n", argv[0]);
    return 2;
}
