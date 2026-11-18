// suppress_demo.cpp —— 隐式移动的抑制规则：声明了拷贝构造（或析构），移动就不再隐式生成
// 此时 std::move 照样"能编译"——只是请求被退化成拷贝（右值也能绑 const T&）。
// 修复 = 显式 =default 移动成员。
#include <cstdio>
#include <utility>

struct OnlyCopy {
    static int copies;
    static int moves;
    OnlyCopy() = default;
    OnlyCopy(const OnlyCopy&) { ++copies; }     // 用户声明了拷贝构造 → 隐式移动被抑制
    // （用户声明析构函数同样会抑制；此处以拷贝构造为例）
};
int OnlyCopy::copies = 0;
int OnlyCopy::moves = 0;

struct WithDefaultMove {
    static int copies;
    static int moves;
    WithDefaultMove() = default;
    WithDefaultMove(const WithDefaultMove&) { ++copies; }
    // 显式声明移动成员即恢复移动（=default 或手写都行）；这里手写以便计数器观测
    WithDefaultMove(WithDefaultMove&&) noexcept { ++moves; }
    WithDefaultMove& operator=(WithDefaultMove&&) noexcept = default;
};
int WithDefaultMove::copies = 0;
int WithDefaultMove::moves = 0;

int main() {
    OnlyCopy a;
    OnlyCopy b = std::move(a);          // 想移动，实际发生的是拷贝
    std::printf("OnlyCopy:      std::move 后 copies=%d moves=%d（移动请求退化为拷贝）\n",
                OnlyCopy::copies, OnlyCopy::moves);

    WithDefaultMove c;
    WithDefaultMove d = std::move(c);   // 显式移动成员让移动真正发生
    (void)d;
    std::printf("WithDefaultMove: std::move 后 copies=%d moves=%d（显式移动成员恢复了移动）\n",
                WithDefaultMove::copies, WithDefaultMove::moves);

    if (OnlyCopy::moves != 0 || OnlyCopy::copies != 1 ||
        WithDefaultMove::moves != 1 || WithDefaultMove::copies != 0) {
        std::fprintf(stderr, "断言失败：抑制/恢复行为与预期不符\n");
        return 1;
    }
    std::printf("结论：写了拷贝构造的类，std::move 不报错也不移动——计数器让退化现形；\n");
    std::printf("      修复只需显式声明移动成员（=default 或手写均可）。\n");
    return 0;
}
