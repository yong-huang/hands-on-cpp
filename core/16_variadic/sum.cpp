// sum.cpp —— 可变参数模板求和：递归展开（C++11） vs 折叠表达式（C++17），空包处理对照
#include <cstdio>

// C++11 递归展开：需要终止函数（空包会编译失败——没有 0 参数的重载）
int sum_recursive() { return 0; }                       // 终止：0 个参数
template <typename T, typename... Rest>
int sum_recursive(T first, Rest... rest) {
    return first + sum_recursive(rest...);              // 每层剥一个参数
}

// C++17 折叠表达式：一元右折叠 (args + ...)；空包必须给初始值
template <typename... Args>
int sum_fold(Args... args) {
    return (args + ... + 0);                            // 二元折叠：空包返回 0
}
template <typename... Args>
int sum_fold_strict(Args... args) {
    return (args + ...);                                // 一元折叠：空包是编译错误
}

int main() {
    const int r1 = sum_recursive(1, 2, 3, 4);
    const int r2 = sum_fold(1, 2, 3, 4);
    const int r3 = sum_fold();                          // 空包 + 二元折叠 → 0
    std::printf("递归 sum(1,2,3,4)=%d\n折叠 sum(1,2,3,4)=%d\n折叠空包 sum()=%d\n", r1, r2, r3);

    if (r1 != 10 || r2 != 10 || r3 != 0) {
        std::fprintf(stderr, "断言失败：求和结果不符\n");
        return 1;
    }
    // sum_fold_strict();                                // ❌ 空包给一元折叠 → 编译错误：
    // error: no matching overload（折叠空包无初始值）
    std::printf("断言通过：递归需终止函数，折叠需空包初始值（+0）——两条互补规则\n");
    return 0;
}
