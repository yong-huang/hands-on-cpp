/* 20 · noexcept 与栈展开：terminate 的另外两个入口
 * case A: 异常试图逃出 noexcept 函数 → 违反 noexcept 承诺 → 直达 std::terminate
 *         （栈从未展开，调用方帧完整保留 —— 对照项目 15"两阶段找完才 terminate"）
 * case B: 栈展开（第二阶段，跑析构）途中析构函数再抛异常 → 双重异常 → std::terminate
 *         （bt 能同时看到最初异常的 throw 帧 work 与展开途中再抛的帧 ~Guard）
 *
 * 两个 case 各自独立崩溃，共用一个二进制，argv[1] 选择：a / b
 */
#include <cstdio>      /* printf, setvbuf */
#include <cstring>     /* strcmp */
#include <stdexcept>   /* runtime_error */

/* ============ case A：noexcept 违反 ============ */

/* 会抛异常的普通函数（它自己没被标 noexcept，抛异常完全合法） */
static void helper_that_throws() {
    throw std::runtime_error("boom from helper");  /* ← 异常从这里起飞 */
}

/* noexcept 承诺：这个函数不抛任何异常。
 * 编译器据此在函数出口铺好暗桩：异常若试图穿越本帧，不找 catch、不展开，
 * 直接把异常转交给 std::terminate —— 违反承诺不是未定义行为，是确定的终止。 */
static void cleanup() noexcept {
    helper_that_throws();   /* ← 异常到达这里，试图逃出 noexcept 帧：违规点 */
}

/* cleanup 的调用方：这个帧是"栈未展开"的关键证据。
 * 若栈已展开（如项目 15 的两阶段协议走完第二阶段），本帧连同局部变量早被拆掉；
 * case A 里栈原封不动，core 的 bt 里本帧完整在场，info locals 还能读 checkpoint。 */
static void stage_a_run() {
    const int checkpoint = 42;   /* 局部变量：调用方帧存活的活体证据 */
    printf("A: 进入 cleanup（checkpoint=%d，noexcept 帧将在这里破防）\n", checkpoint);
    cleanup();                   /* ← 调用方帧：bt 里必须完整保留 */
    printf("A: 永远不会执行\n");  /* 控制流到不了这里 */
}

/* ============ case B：栈展开期间析构再抛（双重异常） ============ */

/* RAII 守卫：析构函数里抛异常。
 * 析构函数默认就是 noexcept（隐式），栈展开途中它再抛 = 在异常处理中途
 * 又出现新异常 = 双重异常（double fault），标准规定直接 std::terminate。 */
struct Guard {
    const char *name;
    explicit Guard(const char *n) : name(n) {
        printf("B: Guard(%s) 构造\n", name);
    }
    ~Guard() {
        printf("B: ~Guard(%s) 析构（栈展开途中，即将再抛）\n", name);
        throw std::runtime_error("second boom during unwinding");  /* ← 展开途中再抛 */
    }
};

/* work 抛出第一个异常；栈展开进入 work 帧时要析构局部对象 g → 触发 ~Guard */
static void work() {
    Guard g("resource");   /* 局部对象：第二阶段展开到本帧时要跑它的析构 */
    printf("B: work 抛出第一个异常（first boom，开始两阶段栈展开）\n");
    throw std::runtime_error("first boom from work");   /* ← 最初异常从这里起飞 */
}

/* 调用方 catch 齐全也没用：异常在"找 catch 的路上"（第二阶段析构）死于车祸，
 * 第一个异常永远抵达不了下面的 catch 块 —— 证明 catch 数量与本案无关。 */
static void stage_b_run() {
    try {
        work();
    } catch (const std::runtime_error &) {
        printf("B: 永远不会执行（第一个异常从未抵达这里）\n");
    }
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);   /* 无缓冲：abort 前把自述输出落袋 */
    if (argc < 2 || (argv[1][0] != 'a' && argv[1][0] != 'b')) {
        printf("用法: %s a|b   (a=noexcept 违反, b=展开途中析构再抛)\n", argv[0]);
        return 2;
    }
    if (argv[1][0] == 'a') {
        printf("main: case A —— noexcept 违反 → terminate\n");
        stage_a_run();
    } else {
        printf("main: case B —— 栈展开期间析构再抛 → terminate\n");
        stage_b_run();
    }
    printf("永远不会执行\n");
    return 0;
}
