// test_forwarding.cpp —— 完美转发验收：工厂零多余拷贝 / 左右值分流 / emplace 对照
#include <cstdio>
#include <vector>

#include "counter.h"
#include "forwarding.h"

static int passed = 0;
#define CHECK(cond)                                                    \
    do {                                                               \
        if (cond) { ++passed; }                                        \
        else {                                                         \
            std::fprintf(stderr, "断言失败 %s:%d: %s\n",                \
                         __FILE__, __LINE__, #cond);                    \
            return 1;                                                   \
        }                                                               \
    } while (0)

static Widget make_copy(Widget w) { return w; }   // 按值形参：必然产生一次拷贝或移动

int main() {
    // 1. 工厂：实参原地构造进堆对象，全程零拷贝零移动
    Widget::copies = Widget::moves = 0;
    auto p = my_make_unique<Widget>(42);
    CHECK(Widget::copies == 0 && Widget::moves == 0 && p->v == 42);
    std::printf("1. my_make_unique<Widget>(42)：copies=%d moves=%d（原地构造）\n",
                Widget::copies, Widget::moves);

    // 2. invoke 分流：左值实参多付一次拷贝，右值实参全程移动（forward 的功劳）
    // 计数含 make_copy 形参构造与 return 的隐式移动，两版差值是关键
    Widget w(5);
    Widget::copies = Widget::moves = 0;
    Widget r1 = invoke(make_copy, w);           // 左值实参：形参拷贝 + 返回移动
    CHECK(Widget::copies == 1 && Widget::moves == 1);
    Widget::copies = Widget::moves = 0;
    Widget r2 = invoke(make_copy, Widget(9));   // 右值实参：形参走移动 + 返回移动
    CHECK(Widget::copies == 0 && Widget::moves == 2 && r2.v == 9);
    std::printf("2. invoke 左值→1 拷贝 1 移动；右值→0 拷贝 2 移动（零拷贝）\n");

    // 3. emplace_back vs push_back：同样是转发思想的落地（只看增量）
    Widget::copies = Widget::moves = 0;
    std::vector<Widget> v1;
    v1.emplace_back(3);                          // 原地构造：int 直接喂给构造函数
    CHECK(Widget::copies == 0 && Widget::moves == 0);
    Widget::copies = Widget::moves = 0;
    std::vector<Widget> v2;
    v2.push_back(Widget(3));                     // 临时对象 → 移动进容器
    CHECK(Widget::moves == 1 && Widget::copies == 0);
    std::printf("3. emplace 原地构造 0 搬运；push_back(临时) 1 次移动\n");

    std::printf("ALL TESTS PASSED (%d 项断言)\n", passed);
    return 0;
}
