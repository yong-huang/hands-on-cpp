// ebo.cpp —— 空类 sizeof==1 与空基类优化（EBO）：继承不占字节，成员占
// EBO 是标准库的看家本领（allocator、比较器零开销并入容器）。
#include <cstdio>
#include <cstddef>

struct Empty {};

struct AsBase : Empty {         // 继承空类：EBO 生效，Empty 不占字节
    long x;
};

struct AsMember {               // 空类作成员：不优化，Empty 独占一个字节再对齐
    Empty e;
    long x;
};

struct Compact {                // C++20 [[no_unique_address]]：对成员也生效
    [[no_unique_address]] Empty e;
    long x;
};

// 布局断言（Apple arm64 实测）
static_assert(sizeof(Empty) == 1,            "空类 1 字节：保证对象地址唯一");
static_assert(sizeof(AsBase) == sizeof(long),      "EBO：空基类零开销");
static_assert(sizeof(AsMember) == 2 * sizeof(long), "成员方式不优化：1 + 填充 + 8");
static_assert(sizeof(Compact) == sizeof(long),     "C++20 [[no_unique_address]] 成员也压缩");

int main() {
    std::printf("sizeof(Empty)=%zu\n", sizeof(Empty));
    std::printf("sizeof(AsBase)=%zu（继承空类：EBO 压到只剩 long）\n", sizeof(AsBase));
    std::printf("sizeof(AsMember)=%zu（作成员：Empty 占 1 + 填充 7 + long 8）\n", sizeof(AsMember));
    std::printf("sizeof(Compact)=%zu（C++20 [[no_unique_address]]：成员也能压）\n", sizeof(Compact));

    // 断言：EBO 与 [[no_unique_address]] 确实省了一倍
    if (sizeof(AsBase) != sizeof(long) || sizeof(Compact) != sizeof(long) ||
        sizeof(AsMember) != 2 * sizeof(long)) {
        std::fprintf(stderr, "断言失败：EBO/成员布局与预期不符\n");
        return 1;
    }
    std::printf("断言通过：继承空类与标注成员都是 %zu 字节，成员方式是 %zu\n",
                sizeof(long), sizeof(AsMember));
    std::printf("应用：std::vector 不为它的 allocator（空类）多付一个字节，靠的就是 EBO\n");
    return 0;
}
