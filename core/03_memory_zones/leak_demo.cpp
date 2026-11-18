// leak_demo.cpp —— 泄漏教学事故现场，由宏选择；默认（不带宏）全部正确释放
// 用法（由脚本驱动）：
//   clang++ -fsanitize=address -DLEAK_NEW  …  → ASan 报 new 未 delete 的泄漏
//   clang++ -fsanitize=address -DLEAK_ARRAY … → ASan 报 new[]/delete 配对错误
//   clang++ -fsanitize=address（不带宏）      → 零报告退出
#include <cstdio>

struct Widget {
    int id;
    Widget() : id(0) { std::printf("Widget() 构造\n"); }   // 数组 new 需要默认构造
    explicit Widget(int i) : id(i) { std::printf("Widget(%d) 构造\n", id); }
    ~Widget() { std::printf("Widget(%d) 析构\n", id); }
};

int main() {
#ifdef LEAK_NEW
    auto* leaked = new Widget(1);        // ❌ new 之后没有 delete：内存泄漏
    std::printf("leaked=%d（永远没人释放它）\n", leaked->id);
#endif
#ifdef LEAK_ARRAY
    auto* arr = new Widget[3];           // ❌ 数组版必须配 delete[]，误写 delete：
    delete arr;                          //    只析构一个元素，且分配器配对错误
    std::printf("arr[0] 已被误用单对象 delete 释放\n");
#endif

    // 对照组：正确写法（不带宏时是唯一路径）
    auto* ok1 = new Widget(9);
    delete ok1;                          // ✅ 单对象 new ↔ delete
    auto* ok2 = new Widget[2];
    delete[] ok2;                        // ✅ 数组 new[] ↔ delete[]
    std::printf("正确路径：全部释放完毕，ASan 应零报告退出\n");
    return 0;
}
