/* 22 · C++ 线程崩溃：std::thread 的终止链与 joinable 陷阱
 * case A: worker 线程函数抛异常无人捕获 → 线程边界直达 std::terminate → abort。
 *         线程边界上没有隐式 catch（主线程的 catch 帮不了 worker 的异常）；
 *         实测 GCC 13.3 下 terminate 从 __cxa_throw 直接调出，栈从未展开，
 *         bt = 项目 15 式完整终止链 + 底部挂着的 std::thread 启动链
 *         （_M_run → 启动入口 → start_thread）——凭它认出"这帧栈属于 std::thread"。
 * case B: std::thread 对象析构时仍 joinable（既不 join 也不 detach）
 *         → ~thread() 检查 joinable 后调 std::terminate，stderr 横幅
 *         "terminate called without an active exception"。
 *         terminate 发生在析构线程的上下文，没有异常在飞，栈从未展开：
 *         bt 完整，~thread 帧与业务行（析构点）都在。
 *
 * 两个 case 各自独立崩溃，共用一个二进制，argv[1] 选择：a / b
 */
#include <cstdio>      /* printf, snprintf, setvbuf */
#include <cstring>     /* strcmp */
#include <stdexcept>   /* runtime_error */
#include <thread>      /* std::thread */
#include <unistd.h>    /* usleep */

/* ============ case A：worker 抛异常无人捕获 ============ */

/* 正常 worker：慢速干活。肇事者第 1 轮就炸，此刻它们必然还在
 * usleep 里——thread apply all bt 才能收齐全员（竞态设计同项目 21） */
static void normal_worker(int id) {
    for (int i = 0; i < 8; i++) {
        printf("worker%d: working %d\n", id, i);
        usleep(300 * 1000);
    }
    printf("worker%d: done\n", id);
}

/* 肇事 worker：消息动态拼接含业务数值（编译期不存在于 .rodata）。
 * 线程函数没有 try/catch：异常沿本帧向上找 handler，本线程找不到；
 * 线程边界没有隐式 catch——主线程 catch 块里的 handler 与本线程无关，
 * 异常止步于本线程（实测 terminate 从 __cxa_throw 直接调出） */
static void boom_worker(int order, int qty) {
    usleep(150 * 1000);   /* 等两个正常 worker 进入 usleep，全员在场 */
    char msg[80];
    snprintf(msg, sizeof msg, "worker boom #%d: order=%d", order, qty);
    throw std::runtime_error(msg);   /* ← throw 行：无人 catch，边界直达 terminate */
}

static void stage_a_run() {
    printf("A: main 起 3 个 worker（2 正常 + 1 肇事），无人 catch\n");
    std::thread t1(normal_worker, 1);
    std::thread t2(normal_worker, 2);
    std::thread t3(boom_worker, 3, 42);
    /* 三个 join 依次等：崩溃瞬间主线程停在 t1.join() 的 futex 等待里——
     * all_bt 全景中这帧就是"主线程只是路过"的证据（对照项目 21 的 pthread_join）。
     * 就算在这外围包一层 try/catch 也救不了 worker：catch 只能接住本线程栈上的异常 */
    t1.join();   /* ← 主线程停在 join 的 futex 等待：core 里能看到它等在哪 */
    t2.join();
    t3.join();
    printf("A: 永远不会执行\n");   /* 控制流到不了这里 */
}

/* ============ case B：joinable 线程被析构 ============ */

/* 长睡眠 worker：正常干活。若程序活着它能跑完——但它等不到 */
static void sleeper_worker(int id) {
    for (int i = 0; i < 10; i++) {
        printf("sleeper%d: sleeping %d\n", id, i);
        usleep(500 * 1000);
    }
    printf("sleeper%d: done\n", id);
}

/* joinable 陷阱本体：线程已启动、对象交给栈托管，却不 join 不 detach。
 * 函数返回即析构：~thread() 见 joinable()==true → std::terminate。
 * 对比三种正确姿势（任选其一，都能让析构时 joinable()==false）：
 *   t.join();                            // 等它干完（本案得等满 5 秒）
 *   t.detach();                          // 放手——生命周期风险自负（README Q4）
 *   std::jthread jt(sleeper_worker, 2);  // C++20 RAII：析构自动 request_stop+join */
static void launch_and_forget(int id) {
    std::thread t(sleeper_worker, id);   /* ← 起长睡眠线程 */
    printf("B: t 已启动（joinable=%d），main 既不 join 也不 detach\n", t.joinable() ? 1 : 0);
    usleep(100 * 1000);   /* 假装忙别的：给 sleeper 时间进入睡眠循环，
                             崩溃瞬间它的帧才定格在业务行（对照线程） */
    printf("B: main 忙完了 —— 即将离开作用域，t 将带着 joinable 状态析构\n");
}                                        /* ← t 在这里析构：joinable → std::terminate */

static void stage_b_run() {
    launch_and_forget(2);
    printf("B: 永远不会执行\n");
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);   /* 无缓冲：崩前自述落袋 */
    if (argc < 2) {
        printf("用法: %s a|b\n", argv[0]);
        return 1;
    }
    if (strcmp(argv[1], "a") == 0) {
        stage_a_run();
    } else if (strcmp(argv[1], "b") == 0) {
        stage_b_run();
    } else {
        printf("未知 case: %s\n", argv[1]);
        return 1;
    }
    return 0;
}

/* ---- 两个 terminate 入口在 bt 上的分野（断案提要） ----
 * case A：异常在飞（after throwing）——terminate 从 __cxa_throw 调出，链长在肇事
 *         worker 栈上，bt 底部挂 std::thread 启动链（_M_run → 启动入口 → start_thread）
 * case B：无异常在飞（without an active exception）——terminate 从 ~thread() 调出，
 *         链长在析构者（主线程）栈上，~thread 帧与析构业务行相邻
 * 读法：SIGABRT 的 bt 顶是投递帧，先跳过 #0-#3，再沿链找案发行 */
