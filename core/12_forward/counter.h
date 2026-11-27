// counter.h —— 带拷贝/移动/存活计数的类型：让每一次"多余的搬运"现形
#pragma once
#include <cstdio>

struct Widget {
    static int copies;   // 拷贝构造次数
    static int moves;    // 移动构造次数
    static int alive;    // 当前存活数（配对检查用）
    int v;

    explicit Widget(int v) : v(v) { ++alive; }
    Widget(const Widget& o) : v(o.v) { ++copies; ++alive; }
    Widget(Widget&& o) noexcept : v(o.v) { ++moves; ++alive; o.v = -1; }
    Widget& operator=(const Widget& o) { v = o.v; ++copies; return *this; }
    Widget& operator=(Widget&& o) noexcept { v = o.v; ++moves; return *this; }
    ~Widget() { --alive; }
};
inline int Widget::copies = 0;
inline int Widget::moves = 0;
inline int Widget::alive = 0;
