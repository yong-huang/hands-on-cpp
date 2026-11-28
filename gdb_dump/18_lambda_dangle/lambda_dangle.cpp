// =============================================================================
// 18 · lambda 捕获悬垂 —— 闭包比被捕获者活得久
// 编译: g++ -g -O0 -Wall -Wextra -o build/lambda_dangle lambda_dangle.cpp
// 用法: build/lambda_dangle ref|empty
//   ref   — case A：lambda 按引用捕获堆对象，delete 后延迟调用 → SIGSEGV（139）
//   empty — case B：调用空 std::function → bad_function_call → SIGABRT（134）
// =============================================================================
#include <cstdio>       /* printf/fprintf/setvbuf */
#include <cstring>      /* memset/strcmp */
#include <functional>   /* std::function */

/* 256KB 的 inline 数组让整个对象远超 glibc 的 mmap 阈值（默认 128KB）：
   new BigNode 直接向内核要一段匿名映射，delete 时整段 munmap 归还 OS——
   悬垂访问不再是"读到旧数据"（项目 9 的小块走 tcache，静默），而是访问
   未映射地址，确定性 SIGSEGV（项目 17 的 string_view 同款手法）。

   取证设计取舍（README 详述）：必须捕获"堆对象"的引用——闭包里存的是
   稳定堆地址，释放后访问必崩；不要捕获栈局部变量的引用再读，栈页始终
   映射着，读到垃圾指针再解引用不保证每次崩。 */
struct BigNode {
    char data[256 * 1024];
};

/* ---- case A：引用捕获悬垂（SIGSEGV，exit 139）----
   时序：new（mmap 页就位）→ 按引用捕获注册进 std::function
   → delete big（munmap，页归还 OS）→ 延迟调用 cb() → 写悬垂页 → SIGSEGV。
   这就是生产"回调注册模式"的模型：注册时对象活着，触发时对象已死。

   闭包布局：[&node = *big] 编译后闭包只有一个指针成员（8B，存 &*big），
   塞进 std::function 的 16B 小对象缓冲里住在栈上；被捕获者 big 在堆上——
   闭包与被捕获者是两个生命周期，本案让后者先死。
   经 std::function 调用还有个取证红利：bt 里会出现 _M_invoke 模板跳板帧，
   证明"这是回调，不是直接函数调用"。 */
static int case_ref() {
    std::printf("[ref] new BigNode: %zuKB（> 128KB 阈值 → 走 mmap 分配）\n",
                sizeof(BigNode) / 1024);
    auto* big = new BigNode;
    std::memset(big->data, 'A', 64);        /* 先摸一遍内存，mmap 页就位 */

    std::function<void()> cb = [&node = *big]() {
        node.data[0] = 'X';                 /* ← 悬垂写入点：node 编译后是闭包里的指针 */
    };
    std::printf("[ref] 回调已注册进 std::function（闭包持有 *big 的引用）\n");
    std::printf("[ref] delete big —— 256KB 块 munmap 归还 OS，引用悬空\n");
    delete big;

    std::printf("[ref] 延迟调用 cb()（模拟定时器/回调触发）\n");
    cb();                                   /* ← SIGSEGV：写已 munmap 的堆页 */
    std::printf("[ref] 执行不到这里\n");
    return 0;
}

/* ---- case B：空 std::function（SIGABRT，exit 134）----
   声明后从未赋值 → function 处于空状态，operator() 直接
   throw std::bad_function_call；无人捕获 → std::terminate → abort
   （与项目 15 的未捕获异常同一条终止链，但 throw 点在 libstdc++ 内部） */
static int case_empty() {
    std::printf("[empty] std::function<void()> f; —— 声明后未赋值（空状态）\n");
    std::function<void()> f;
    std::printf("[empty] 直接调用 f() —— bad_function_call 即将起飞\n");
    f();                                    /* ← 空 function 调用行：throw bad_function_call */
    std::printf("[empty] 执行不到这里\n");
    return 0;
}

int main(int argc, char* argv[]) {
    setvbuf(stdout, NULL, _IONBF, 0);       /* 无缓冲：崩溃前把自述打印全部落袋 */
    if (argc != 2) {
        std::fprintf(stderr, "用法: %s ref|empty\n", argv[0]);
        return 2;
    }
    if (std::strcmp(argv[1], "ref") == 0) {
        return case_ref();
    }
    if (std::strcmp(argv[1], "empty") == 0) {
        return case_empty();
    }
    std::fprintf(stderr, "用法: %s ref|empty\n", argv[0]);
    return 2;
}
