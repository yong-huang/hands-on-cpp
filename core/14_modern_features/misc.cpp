// misc.cpp —— C++11/14 特性小合集：enum class / nullptr / 类内初始化 / range-for / 泛型 lambda
#include <cstdio>
#include <string>
#include <vector>

enum class Color : char { Red, Green, Blue };     // enum class：强类型 + 指定底层类型

struct Config {
    int timeout = 30;                             // 类内成员初始化（C++11）
    std::string name = "default";
};

int main() {
    // nullptr：类型安全的空指针（NULL 是宏 0，重载时会错配）
    auto greet = [](const char*) { return "c-string"; };
    auto greet2 = [](int) { return "int"; };
    if (std::string(greet(nullptr)) != "c-string") return 1;   // nullptr 选 const char* 版
    if (std::string(greet2(0)) != "int") return 1;             // 0 会选 int 版——这就是区别
    std::printf("nullptr 精确匹配指针重载；0 会被当成 int（NULL 的历史坑）\n");

    // enum class：不能隐式转 int，作用域内命名
    Color c = Color::Green;
    // int bad = c;                              // ❌ 编译不过：不能隐式转换
    int good = static_cast<int>(c);              // ✅ 显式转换
    if (good != 1) return 1;
    std::printf("enum class：Green=%d（需显式转换，无隐式漏出）\n", good);

    // 类内初始化 + range-for
    std::vector<Config> configs(2);
    for (auto& cfg : configs)                    // C++11 range-for
        cfg.timeout += 1;
    std::printf("range-for：timeout=%d,%d（默认 30+1）\n", configs[0].timeout, configs[1].timeout);

    // 泛型 lambda（C++14）：形参写 auto
    auto sized = [](const auto& container) { return container.size(); };
    std::vector<int> vi{1, 2, 3};
    std::string s = "hello";
    if (sized(vi) != 3 || sized(s) != 5) return 1;
    std::printf("泛型 lambda：sized(vi)=%zu sized(s)=%zu（同一模板对不同类型）\n",
                sized(vi), sized(s));

    std::printf("C++11/14 特性合集断言全部通过\n");
    return 0;
}
