// overflow_demo.cpp —— ASan 在 macOS 上真正能抓的：堆越界写
// 分配 3 个 int，写第 4 个：越界踩到红区（分配器在块尾布置的毒化内存），ASan 当场报
#include <cstdio>

int main() {
    auto* p = new int[3];
    std::printf("p[3] 越界写入前（分配的是 3 个 int）\n");
    p[3] = 7;                       // ❌ 越界写：离块尾一个元素，踩中 ASan 红区
    std::printf("%d\n", p[3]);      // 到不了这里（ASan 版）；无 ASan 版会静默破坏堆
    delete[] p;
    return 0;
}
