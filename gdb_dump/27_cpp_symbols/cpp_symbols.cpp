/* 27 · C++ 符号断案 —— mangled 名经 c++filt 可译，容器经 pretty-printer 可读
 *
 * 案情：find_threshold() 返回 NULL（配置缺失）→ audit_batch 读 *threshold
 * → SIGSEGV。崩溃帧里留着两个可 print 的容器：局部 snapshot 与引用 batch。
 *
 * 本程序的符号名是教学标本。g++ 按 Itanium ABI 把每个函数编译成唯一符号：
 *
 *   audit_batch<int>  →  _Z11audit_batchIiEiPKcRKSt6vectorIT_SaIS3_EEPKi
 *   逐段读：_Z 前缀（C++ mangled 名标志）
 *           11audit_batch     名字长度 11 + 名字本身
 *           IiE               模板参数表 <int>（I 开头、E 结尾、i = int）
 *           iPKcRKSt6vectorI… 参数表：int / char const* /
 *                             std::vector<int> const&（St6vector = std::vector）
 *   main  →  main             C 链接风格，不 mangle——bt 里它是裸名
 *
 * 编译: g++ -g -O0 -Wall -Wextra -o build/cpp_symbols cpp_symbols.cpp
 */
#include <cstddef>       /* size_t */
#include <cstdio>        /* printf */
#include <string>        /* string */
#include <type_traits>   /* is_integral_v（if constexpr 分派用） */
#include <vector>        /* vector */

/* 案发根源：配置查询返回空指针——阈值缺失，调用方却未检查。
 * 现实里常是 "config_get("threshold") 失败" 的返回值；NULL 一路传进审计函数。 */
static const int* find_threshold() {
    return NULL;
}

/* 审计函数（模板）：崩溃帧。mangled 名编码了模板参数 T（见文件头解剖图）。
 * snapshot 是本帧的局部容器：崩溃瞬间已填充完毕——
 * pretty-printer 与裸内部两种读法在它身上都有戏（姿势二/三的取证对象）。 */
template <typename T>
int audit_batch(const char* label, const std::vector<T>& batch, const int* threshold) {
    std::vector<int> snapshot;                    /* 局部容器：取证对象 */
    for (const T& item : batch) {
        snapshot.push_back(item);                 /* item 是左值 → 实例化 push_back(const int&) */
    }
    std::printf("[audit] %s: 快照 %zu 项，取阈值\n", label, snapshot.size());
    return *threshold;       /* ← 案发行：threshold 为 NULL，读 0 号地址 → SIGSEGV */
}

/* 批次处理（模板）：对字符串批次只打印；对数值批次末尾追加审计——案发路径。
 * 两个实例 process_batch<int> / process_batch<std::string> 共用源码、
 * 各有唯一符号——重载与模板之所以必须 mangle，就是为了这种"同名不同型"。 */
template <typename T>
void process_batch(const char* label, const std::vector<T>& batch) {
    std::printf("[batch] %s: %zu 项待审\n", label, batch.size());
    if constexpr (std::is_integral_v<T>) {        /* 字符串批次没有"阈值"概念，跳过 */
        int verdict = audit_batch(label, batch, find_threshold());
        std::printf("[batch] %s: 审计结论 %d\n", label, verdict);
    }
}

int main() {
    setvbuf(stdout, NULL, _IONBF, 0);             /* 无缓冲：崩溃前的话都落袋 */
    std::printf("main: 准备两个批次\n");

    std::vector<int> numbers;                     /* vector<int> 局部容器 */
    numbers.push_back(100);                       /* 右值 → 实例化 push_back(int&&) */
    numbers.push_back(200);
    numbers.push_back(300);                       /* 3 次 push_back：capacity 走 1→2→4 */

    std::vector<std::string> words;               /* vector<string> 局部容器 */
    words.push_back("alpha");
    words.push_back("beta");
    words.push_back("gamma");

    std::printf("main: 先处理字符串批次（正常路径）\n");
    process_batch("words", words);                /* T = std::string：正常返回 */

    std::printf("main: 再处理数值批次（审计路径，案发）\n");
    process_batch("numbers", numbers);            /* T = int：进 audit_batch 案发 */
    std::printf("main: 永远不会执行到这里\n");
    return 0;
}
