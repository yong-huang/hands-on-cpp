// 02 · 实验一：detach 陷阱 —— 脱管的线程摸着已销毁的栈帧
// 用法: ./build/detach_bad|detach_fixed bad|fixed （由 02_thread_lifecycle.sh 构建与调用）
//   bad   : std::thread 引用栈上局部变量后 detach()，宿主函数返回 → 栈帧销毁，
//           worker 继续读写这块"坟场内存"；同时它与主线程的写入构成数据竞争
//   fixed : jthread 不脱管，作用域结束自动 join；stop_token 让 worker 干净收尾
//
// 检测分工（实测结论）：
//   TSan —— 抓 worker 与主线程对同一变量的数据竞争（悬垂的伴生证据）
//   ASan + detect_stack_use_after_return=1 —— 稳定检出纯悬垂（stack-use-after-return）
#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

using namespace std::chrono_literals;

namespace {
constexpr int kMainWrites = 100;  // 主线程坏版本的写入次数（与 worker 的读取窗口重叠）
}  // namespace

// ---- 坏版本：detach 之后没人管 worker，栈帧却先死了 ----
void run_bad() {
    std::printf("[bad]   宿主函数进入\n");
    int progress = 0;  // 栈上局部变量：worker 的引用即将变成悬垂引用
    {
        std::thread worker([&progress] {  // 故意按引用捕获栈变量
            for (int i = 0; i < 300; ++i) {
                int snap = progress;  // 数据竞争：与主线程的写入无任何同步
                (void)snap;
                std::this_thread::sleep_for(1ms);
            }
        });
        worker.detach();  // 脱管：从此 join 不了，出了作用域连对象都没了
    }
    for (int i = 0; i < kMainWrites; ++i) {
        progress = i;  // 主线程继续写：与 worker 的读取构成竞争窗口
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    std::printf("[bad]   宿主函数返回——栈帧销毁，worker 还在读写这块内存\n");
}  // ← progress 死亡；worker 的下一次读取就是悬垂访问（约再跑 200ms）

// ---- 修复版：不脱管 + jthread 自动 join + stop_token 干净收尾 ----
void run_fixed() {
    std::printf("[fixed] jthread 版本进入\n");
    std::atomic<int> progress{0};  // 共享数据换原子类型，写读不再竞争
    {
        std::jthread worker([&progress](std::stop_token st) {
            while (!st.stop_requested()) {  // 取消请求一到就收尾，不恋战
                ++progress;
                std::this_thread::sleep_for(1ms);
            }
        });
        for (int i = 0; i < kMainWrites; ++i) {
            progress.fetch_add(1);
            std::this_thread::sleep_for(std::chrono::microseconds(200));
        }
    }  // jthread 析构：先 request_stop，再 join——永不脱管，永不悬垂
    std::printf("[fixed] ✅ worker 已 join，共享计数 %d，无脱管无悬垂\n", progress.load());
}

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "bad";
    if (mode == "bad") {
        run_bad();
        // 主进程必须保持存活：run_bad 返回即栈帧销毁，若此刻进程退出，
        // 脱管 worker 被直接杀掉，悬垂访问根本来不及发生（/tmp 探针实测的教训）
        std::this_thread::sleep_for(400ms);
        return 0;
    }
    if (mode == "fixed") { run_fixed(); return 0; }
    std::printf("用法: %s bad|fixed\n", argv[0]);
    return 2;
}
