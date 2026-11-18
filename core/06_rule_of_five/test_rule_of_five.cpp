// test_rule_of_five.cpp —— 移动后状态与 Rule of Zero 对照，ASan 在场
// 验收点：移动后对象"有效但未指定"——本实现取确定性子集：源为空、可重新赋值、可安全析构。
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>

#include "my_string_v2.h"

static int passed = 0;
#define CHECK(cond)                                                    \
    do {                                                               \
        if (cond) { ++passed; }                                        \
        else {                                                         \
            std::fprintf(stderr, "断言失败 %s:%d: %s\n",                \
                         __FILE__, __LINE__, #cond);                    \
            return 1;                                                   \
        }                                                               \
    } while (0)

int main() {
    // 1. 移动构造：资源易主，源确定性置空
    MyString s("payload");
    MyString t = std::move(s);
    CHECK(t.size() == 7 && std::strcmp(t.c_str(), "payload") == 0);
    CHECK(s.size() == 0 && s.c_str()[0] == '\0');   // 本实现：移动后源为空
    std::printf("1. 移动构造：t=\"%s\"，s 为空（源可安全读）\n", t.c_str());

    // 2. 移动后对象可重新赋值、可析构（"有效"的承诺）
    s = MyString("again");                           // 对已移动对象赋新值
    CHECK(s.size() == 5 && std::strcmp(s.c_str(), "again") == 0);
    std::printf("2. 已移动的 s 重新赋值：\"%s\"（有效但未指定的本实现取值：空）\n", s.c_str());

    // 3. 自移动：守卫挡下，对象原样保留（std::string 等标准类型此处是未指定行为）
    //    -Wself-move 警告正是编译器对自移动的提示；此处故意触发，局部豁免
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wself-move"
    MyString u("selfmove");
    u = std::move(u);
#pragma clang diagnostic pop
    CHECK(u.size() == 8 && std::strcmp(u.c_str(), "selfmove") == 0);
    std::printf("3. 自移动被守卫挡下：u=\"%s\" 原样保留\n", u.c_str());

    // 4. 移动赋值：释放旧资源 + 接管新资源
    MyString m("old-value");
    m = std::move(t);                                // t 的 "payload" 接管 m，"old-value" 被释放
    CHECK(m.size() == 7 && std::strcmp(m.c_str(), "payload") == 0);
    CHECK(t.size() == 0);
    std::printf("4. 移动赋值：m 接管 \"payload\"，t 置空\n");

    // 5. Rule of Zero 对照：成员全是值语义类型，五件套一个都不写
    struct ZeroRules {
        std::string name;
        int id;
    };
    ZeroRules z1{"abc", 1};
    ZeroRules z2 = z1;                               // 默认拷贝 = 深拷贝（string 自己管资源）
    ZeroRules z3 = std::move(z1);                    // 默认移动 = 成员逐个移动
    CHECK(z2.name == "abc" && z3.name == "abc" && z1.name.empty());
    std::printf("5. Rule of Zero：默认成员拷贝/移动全部正确，零手写\n");

    std::printf("ALL TESTS PASSED (%d 项断言)\n", passed);
    return 0;
}
