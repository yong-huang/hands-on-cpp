// only_number.cpp —— enable_if 限定"仅算术类型可调用"：违规类型编译失败（由宏选择）
// 验收：传 string 编译报错（报错原文落盘 logs/）；传算术类型正常。
#include <cstdio>
#include <string>
#include <type_traits>

template <typename T>
std::enable_if_t<std::is_arithmetic_v<T>, T> only_number(T v) {
    return v * 2;
}

int main() {
#ifdef VIOLATION_STRING
    std::string s = "text";
    auto r = only_number(s);        // ❌ static assertion failed / no matching function
    (void)r;
    return 0;
#else
    const int a = only_number(21);
    const double b = only_number(1.5);
    std::printf("only_number(21)=%d only_number(1.5)=%.1f（算术类型放行）\n", a, b);
    if (a != 42) return 1;
    std::printf("断言通过：enable_if 放行算术类型\n");
    return 0;
#endif
}
