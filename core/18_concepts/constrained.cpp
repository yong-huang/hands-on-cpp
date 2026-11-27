// constrained.cpp —— concept 限定的报错体验 vs SFINAE：违规类型两个都编译失败，报错文案对比
#include <cstdio>
#include <string>
#include <type_traits>

#include "concepts.h"

// SFINAE 版（对照）：错误信息晦涩（no matching function，候选被悄悄剔除）
template <typename T>
std::enable_if_t<std::is_arithmetic_v<T>, T> sfinae_max(T a, T b) {
    return a > b ? a : b;
}

int main() {
    const int a = concept_max(3, 9);
    const double b = concept_max(2.5, 1.5);
    std::printf("concept_max(3,9)=%d concept_max(2.5,1.5)=%.1f（算术类型放行）\n", a, b);
    if (a != 9 || b != 2.5) return 1;

    // concept 对容器式类型的探测
    static_assert(HasSizeAndBegin<std::string>, "string 有 size/begin");
    static_assert(!HasSizeAndBegin<int>, "int 没有 size/begin");
    static_assert(SizedContainer<std::string>, "string 是 SizedContainer");
    static_assert(!SizedContainer<int>, "int 不是");
    std::printf("HasSizeAndBegin: string=true int=false；SizedContainer 同判\n");

#ifdef VIOLATION_STRING
    std::string s = "text";
    auto bad = concept_max(s, s);        // ❌ 约束失败：constraints not satisfied（直指 concept 名）
    (void)bad;
    return 0;
#else
    std::printf("断言通过：concept 限定放行算术类型（string 版报错见 logs/concept_error.txt）\n");
    return 0;
#endif
}
