// arith.cpp —— 指针 +1 跨越 sizeof(T) 字节，不是 1 字节；顺带看一次结构体对齐
#include <cstdio>
#include <cstddef>

struct Node {
    long id;         // 8 字节
    char name[12];   // 12 字节
};                   // 8+12=20，按 8 对齐 → sizeof(Node)=24，尾部 4 字节填充

int main() {
    int ints[4]; double ds[4]; Node ns[4];
    auto delta = [](void* from, void* to) -> long {
        return static_cast<char*>(to) - static_cast<char*>(from);
    };
    const long d1 = delta(&ints[0], &ints[1]);
    const long d2 = delta(&ds[0], &ds[1]);
    const long d3 = delta(&ns[0], &ns[1]);

    std::printf("int*    +1 → %2ld 字节（sizeof(int)=%zu）\n",    d1, sizeof(int));
    std::printf("double* +1 → %2ld 字节（sizeof(double)=%zu）\n", d2, sizeof(double));
    std::printf("Node*   +1 → %2ld 字节（sizeof(Node)=%zu：8+12+4 尾部填充）\n",
                d3, sizeof(Node));

    // 验收断言：偏移必须逐字节等于 sizeof(T)，否则非零退出
    if (d1 != (long)sizeof(int) || d2 != (long)sizeof(double) ||
        d3 != (long)sizeof(Node)) {
        std::fprintf(stderr, "断言失败：指针算术偏移 != sizeof(T)\n");
        return 1;
    }
    std::printf("断言通过：int*/double*/Node* 的 +1 偏移分别等于各自 sizeof\n");
    return 0;
}
