// miss_forward.cpp —— 漏写 std::forward 的退化现场：同一个包装器，转发失效多付一次拷贝
// 正确版 invoke 内是 f(std::forward<Args>(args)...)；错误版写 f(args...)。
// args 是"具名的形参"——永远是左值：不 forward，右值实参进来也会退化成拷贝。
#include <cstdio>
#include <utility>

#include "counter.h"

template <typename... Args>
Widget broken_invoke(Args... args) {       // ❌ 按值收包：转发动作根本没发生（每个形参都是拷贝）
    return Widget(args...);
}

template <typename... Args>
Widget no_forward_invoke(Args&&... args) { // ✅ 万能引用收包，但内部漏写 std::forward
    return Widget(args...);                // ❌ args 具名 → 左值 → Widget(Widget&) 拷贝
}

template <typename... Args>
Widget correct_invoke(Args&&... args) {    // ✅ 万能引用 + std::forward：原类别透传
    return Widget(std::forward<Args>(args)...);
}

int main() {
    Widget::copies = Widget::moves = 0;
    Widget miss = no_forward_invoke(Widget(1));
    std::printf("漏写 forward：copies=%d moves=%d（右值进来也退化为拷贝）\n",
                Widget::copies, Widget::moves);
    const int miss_copies = Widget::copies;

    Widget::copies = Widget::moves = 0;
    Widget good = correct_invoke(Widget(2));
    std::printf("正确 forward：copies=%d moves=%d（右值身份保住了）\n",
                Widget::copies, Widget::moves);
    const int good_moves = Widget::moves;

    if (miss_copies != 1 || good_moves != 1 || Widget::copies != 0) {
        std::fprintf(stderr, "断言失败：退化/透传计数与预期不符\n");
        return 1;
    }
    std::printf("结论：万能引用收包只完成一半——std::forward 才把右值身份还给内层\n");
    return 0;
}
