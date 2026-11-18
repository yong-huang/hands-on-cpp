// const_ub.cpp —— const_cast 修改"真 const"对象：UB 现场（只观察，结果不作依赖）
// 编译器对真 const 可能：把值折叠进指令（读到旧值）、放进只读段（写入段错误）——两个结局都不确定。
#include <cstdio>

const int g_const = 10;                 // 真 const：可能进只读段

int main() {
    const int local_const = 20;         // 真 const：编译器可能把 20 折叠进代码
    const int* p = &local_const;
    int* hacked = const_cast<int*>(p);
    *hacked = 99;                       // UB：对象本身被声明为 const
    // 打印两路读值：直接读可能走编译期折叠（旧值 20），经指针读走内存（99）
    std::printf("直接读 local_const = %d（可能被编译器折叠成旧值）\n", local_const);
    std::printf("经指针读 *hacked     = %d（内存里的新值）\n", *hacked);
    std::printf("两路不一致 = UB 的典型症状：同一变量两个读数\n");

    const int* pg = &g_const;
    std::printf("g_const 地址=%p（常量区，见项目 3 的五区模型）\n",
                reinterpret_cast<const void*>(pg));
    std::printf("结论：const_cast 只该用于'去掉挡路的 const 标签'，不改真 const 对象\n");
    return 0;
}
