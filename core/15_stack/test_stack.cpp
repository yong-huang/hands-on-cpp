// test_stack.cpp —— 三类型实例化单测 + Stack<bool> 特化 sizeof 对照
#include <cstdio>
#include <string>

#include "naive_bool_stack.h"
#include "stack.h"
#include "stack_bool.h"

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

struct Point {                     // 自定义类实例化：无默认构造，验证模板约束
    int x, y;
    Point(int x, int y) : x(x), y(y) {}
    bool operator==(const Point& o) const { return x == o.x && y == o.y; }
};

int main() {
    // 1. 三类型实例化：int / string / 自定义类
    Stack<int> si;
    for (int i = 0; i < 5; ++i) si.push(i);
    CHECK(si.size() == 5 && si.top() == 4);
    si.pop();
    CHECK(si.top() == 3 && si.size() == 4);

    Stack<std::string> ss;
    ss.push("alpha");
    ss.push("beta");
    CHECK(ss.top() == "beta");
    ss.pop();
    CHECK(ss.top() == "alpha");

    Stack<Point> sp;
    sp.push(Point{3, 4});
    CHECK(sp.top() == Point(3, 4) && sp.size() == 1);
    std::printf("1. int/string/自定义类 三类型实例化：push/pop/top/size 全过\n");

    // 2. Stack<bool> 特化：行为与通用版一致
    Stack<bool> sb;
    sb.push(true);
    sb.push(false);
    sb.push(true);
    CHECK(sb.size() == 3 && sb.top() == true);
    sb.pop();
    CHECK(sb.top() == false);
    sb.pop();
    CHECK(sb.top() == true);
    std::printf("2. Stack<bool> 特化：push/pop/top 行为与通用版一致\n");

    // 3. sizeof 对照：100 位，位压缩 vs 逐字节
    NaiveBoolStack naive;
    for (int i = 0; i < 100; ++i) naive.push(i % 2 == 0);
    Stack<bool> packed;
    for (int i = 0; i < 100; ++i) packed.push(i % 2 == 0);
    CHECK(naive.size() == 100 && packed.size() == 100);
    CHECK(packed.top() == naive.top() && packed.top() == false);   // 第 100 个是偶数位 → false
    std::printf("3. sizeof 对照：Naive=%zu 字节 vs 特化=%zu 字节（100 位，%0.1f 倍压缩）\n",
                sizeof(NaiveBoolStack), sizeof(Stack<bool>),
                static_cast<double>(sizeof(NaiveBoolStack)) / sizeof(Stack<bool>));
    static_assert(sizeof(Stack<bool>) < sizeof(NaiveBoolStack),
                  "位压缩特化应显著小于逐字节存储");

    std::printf("ALL TESTS PASSED (%d 项断言)\n", passed);
    return 0;
}
