// dangling.cpp —— 返回捕获局部引用的 lambda：悬空现场（宏选择）
//   -DDANGLING     ：lambda 按引用捕获"堆上的 Log 对象"，但对象随后被 delete
//                    → ASan 确定抓 heap-use-after-free
//   默认（C++14 初始化捕获）：[v = std::move(ptr)] 把所有权搬进闭包 → 干净
#include <cstdio>
#include <memory>
#include <utility>

struct Log {
    int id;
    explicit Log(int i) : id(i) { std::printf("Log(%d) 构造\n", id); }
    ~Log() { std::printf("Log(%d) 析构\n", id); }
    int value() const { return id * 10; }
};

#ifdef DANGLING
auto make_reader() {
    Log* heap_log = new Log(1);
    auto reader = [&obj = *heap_log]() { return obj.value(); };   // ❌ 引用捕获堆对象本身
    delete heap_log;            // 对象没了——闭包里的 obj 引用从此悬空
    return reader;              // 闭包活得比它引用的对象久
}
#else
auto make_reader() {
    auto local = std::make_unique<Log>(1);
    return [v = std::move(local)]() { return v->value(); };   // ✅ 初始化捕获：所有权进闭包
}
#endif

int main() {
    auto reader = make_reader();
    const int v = reader();                        // DANGLING 版：读已析构的堆对象 → UAF
    std::printf("reader() = %d\n", v);
#ifdef DANGLING
    std::printf("读到已析构对象（ASan 应当场报 heap-use-after-free）\n");
#else
    std::printf("断言通过：初始化捕获把所有权搬进闭包，闭包活得比局部变量久也安全\n");
#endif
    return 0;
}
