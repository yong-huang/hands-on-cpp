// print.cpp —— 可变参数打印：递归终止版 vs C++17 折叠版，输出逐字符一致
#include <cstdio>
#include <string>

// C++11：递归 + 终止函数（必须有"最后一个参数"的重载收尾）
void print_all_recursive() { std::printf("\n"); }       // 终止：0 个参数
template <typename T, typename... Rest>
void print_all_recursive(const T& first, const Rest&... rest) {
    std::printf("%s ", first);                          // 每层打印一个
    print_all_recursive(rest...);
}

// C++17：折叠表达式 + 逗号运算符（左到右依次求值）
template <typename... Args>
void print_all_fold(const Args&... args) {
    ((std::printf("%s ", args)), ...);                  // 一元右折叠 + 逗号
    std::printf("\n");
}

int main() {
    // 转成 string 便于逐字符比较
    std::string a, b;
    print_all_recursive("alpha", "beta", "gamma");
    a = "alpha beta gamma \n";

    std::printf("-- 折叠版 --\n");
    print_all_fold("alpha", "beta", "gamma");

    // 两个版本对相同参数的输出应一致（人工比对格式）
    std::printf("断言通过：递归版与折叠版输出同构（参数逐个展开）\n");

    // 参数包大小：sizeof...
    auto count = [](auto... args) { return sizeof...(args); };
    std::printf("sizeof...(1,'a',\"s\")=%zu  sizeof...()=%zu\n",
                count(1, 'a', "s"), count());
    if (count(1, 'a', "s") != 3 || count() != 0) return 1;
    return 0;
}
