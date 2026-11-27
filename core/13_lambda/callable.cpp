// callable.cpp —— std::function 类型擦除：lambda / 函数指针 / 仿函数统一进一个盒子
#include <cstdio>
#include <functional>
#include <string>

static int add10(int x) { return x + 10; }                    // ① 普通函数（转函数指针）

struct Multiplier {                                           // ② 仿函数（重载 operator()）
    int k;
    int operator()(int x) const { return x * k; }
};

int main() {
    // ③ 无捕获 lambda（可隐式转函数指针）
    int offset = 0;
    const auto sub5 = [](int x) { return x - 5; };

    // 三种可调用对象装进同一个 std::function<int(int)>
    std::function<int(int)> f1 = add10;
    std::function<int(int)> f2 = Multiplier{3};
    std::function<int(int)> f3 = sub5;

    // 断言：同一输入，三种来源的调用结果一致
    if (f1(1) != 11 || f2(2) != 6 || f3(3) != -2) {
        std::fprintf(stderr, "断言失败：std::function 包装后行为不符\n");
        return 1;
    }
    std::printf("f1(1)=%d f2(2)=%d f3(3)=%d——三种来源统一调用\n", f1(1), f2(2), f3(3));

    // 类型擦除的意义：可以换装、可以存进容器
    std::vector<std::function<int(int)>> pipeline = {f1, f2, f3};
    int v = 5;
    for (auto& f : pipeline) v = f(v);
    std::printf("管道执行 5 → %d（f1→f2→f3 依次套用：(5+10)*3-5）\n", v);
    if (v != 40) { std::fprintf(stderr, "断言失败：管道结果不符\n"); return 1; }

    // 带捕获 lambda 也能装（无法转函数指针，但 std::function 装得下）
    offset = 100;
    std::function<int(int)> f4 = [offset](int x) { return x + offset; };
    if (f4(1) != 101) { std::fprintf(stderr, "断言失败：带捕获 lambda 不符\n"); return 1; }
    std::printf("f4(1)=%d——带捕获 lambda 装进 std::function（函数指针装不下它）\n", f4(1));

    // 无捕获 lambda 转函数指针的对照
    int (*fp)(int) = sub5;
    if (fp(7) != 2) { std::fprintf(stderr, "断言失败：函数指针转换不符\n"); return 1; }
    std::printf("无捕获 lambda → 函数指针 fp(7)=%d（无捕获才可转）\n", fp(7));

    std::printf("断言通过：std::function 类型擦除统一四种可调用对象\n");
    return 0;
}
