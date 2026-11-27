// deduction.cpp —— auto/decltype 推导 12 组：先手写预测，static_assert 全部验证
// auto 规则同模板推导：去引用、去顶层 const；decltype(变量) 保留一切，decltype(表达式) 看值类别。
#include <cstdio>
#include <type_traits>
#include <vector>

int x = 0;
const int cx = 0;
int& rx = x;
const int& crx = cx;
int arr[5];

auto a1 = cx;        static_assert(std::is_same_v<decltype(a1), int>,        "1 auto 去顶层 const → int");
auto a2 = rx;        static_assert(std::is_same_v<decltype(a2), int>,        "2 auto 去引用 → int");
auto a3 = crx;       static_assert(std::is_same_v<decltype(a3), int>,        "3 auto 去引用+底层 const → int");
auto a4 = arr;       static_assert(std::is_same_v<decltype(a4), int*>,       "4 auto 数组名退化 → int*");
auto a5 = &cx;       static_assert(std::is_same_v<decltype(a5), const int*>, "5 指针保留底层 const → const int*");

decltype(x) d1 = 0;      static_assert(std::is_same_v<decltype(d1), int>,        "6 decltype(变量名) 保留 int");
decltype(cx) d2 = 0;     static_assert(std::is_same_v<decltype(d2), const int>,  "7 decltype 保留 const");
decltype(rx) d3 = x;     static_assert(std::is_same_v<decltype(d3), int&>,       "8 decltype 保留引用");
decltype(crx) d4 = cx;   static_assert(std::is_same_v<decltype(d4), const int&>, "9 保留 const 引用");
decltype(arr) d5;        static_assert(std::is_same_v<decltype(d5), int[5]>,     "10 decltype 数组不退化");
decltype((x)) d6 = x;    static_assert(std::is_same_v<decltype(d6), int&>,       "11 decltype((变量)) 加括号 → 表达式 → 左值 int&");
decltype(x + 0) d7 = 0;  static_assert(std::is_same_v<decltype(d7), int>,        "12 表达式右值 → int（纯右值）");

int main() {
    std::printf("12 组推导全部编译期验证通过（本文件能编译 = 12 条 static_assert 成立）\n");
    std::printf("口诀：auto 学模板（去引用去顶层 const），decltype(变量) 原样保留，\n");
    std::printf("      decltype((x)) 是表达式——左值加引用，右值保持。\n");
    std::printf("第 11 组是经典陷阱：decltype(x) 是 int，decltype((x)) 是 int&。\n");
    return 0;
}
