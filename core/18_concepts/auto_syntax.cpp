// auto_syntax.cpp —— abbreviated 模板语法（C++20）：void f(auto x) 就是模板
#include <cstdio>
#include <string>
#include <type_traits>

#include "concepts.h"

// abbreviated：auto 形参 = 短写的模板；可叠加 concept 限定
std::string describe(IsNumber auto v) { (void)v; return "number"; }
std::string describe(auto v) { (void)v; return "other"; }   // 兜底重载

int main() {
    const auto d1 = describe(42);         // IsNumber 命中
    const auto d2 = describe(std::string("text"));   // 兜底
    std::printf("describe(42)=%s describe(string)=%s（concept 限定参与重载决议）\n",
                d1.c_str(), d2.c_str());
    if (d1 != "number" || d2 != "other") return 1;

    // constrained auto 变量（C++20）：约束不满足直接编译失败
    IsNumber auto num = 42;               // ✅ int 是 number
    static_assert(std::is_same_v<decltype(num), int>);
    std::printf("IsNumber auto num = %d（constrained auto 变量）\n", num);
    std::printf("断言通过：abbreviated 语法与 concept 重载决议实证\n");
    return 0;
}
