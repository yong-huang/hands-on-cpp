// construct.cpp —— 手写 construct<T>(args...)：完美转发原地构造，计数断言零拷贝
#include <cstdio>
#include <utility>

#include "../12_forward/counter.h"

template <typename T, typename... Args>
T construct(Args&&... args) {
    return T(std::forward<Args>(args)...);              // 完美转发给构造函数
}

static Widget make_via_construct(int v) {
    return construct<Widget>(v);                        // int 原样转发给 Widget(int)
}

int main() {
    // 1. 完美转发：int 实参 → 原地构造，零拷贝零移动
    Widget::copies = Widget::moves = 0;
    Widget a = make_via_construct(42);
    if (Widget::copies != 0 || Widget::moves != 0 || a.v != 42) {
        std::fprintf(stderr, "断言失败：construct 应零拷贝零移动\n");
        return 1;
    }
    std::printf("1. construct<Widget>(42)：copies=0 moves=0（int 直接喂给构造函数）\n");

    // 2. 右值 Widget 实参：转发保持右值身份 → 移动构造
    Widget::copies = Widget::moves = 0;
    Widget b = construct<Widget>(Widget(7));
    if (Widget::copies != 0 || Widget::moves != 1 || b.v != 7) {
        std::fprintf(stderr, "断言失败：右值实参应走移动构造\n");
        return 1;
    }
    std::printf("2. construct<Widget>(Widget(7))：copies=0 moves=1（转发保住右值身份）\n");

    // 3. 左值实参：拷贝（源还要用，必要）
    Widget::copies = Widget::moves = 0;
    Widget src(3);
    Widget c = construct<Widget>(src);
    if (Widget::copies != 1 || Widget::moves != 0 || c.v != 3) {
        std::fprintf(stderr, "断言失败：左值实参应拷贝\n");
        return 1;
    }
    std::printf("3. construct<Widget>(src)：copies=1 moves=0（左值转发保住左值身份）\n");

    std::printf("ALL CHECKS PASSED\n");
    return 0;
}
