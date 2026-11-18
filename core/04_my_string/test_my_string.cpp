// test_my_string.cpp —— MyString 自测：深拷贝互不影响 / 自赋值安全 / 传值返回无泄漏
// 编译带 -fsanitize=address：全部断言通过且 ASan 零报告退出，才算过。
#include <cstdio>
#include <cstring>
#include <vector>
#include "my_string.h"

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

static MyString make_greeting() {          // 返回值：整对象按值返回
    return MyString("greeting");           // C++17 保证此处无拷贝（直接构造）
}

static void take_by_value(MyString v) {    // 传值：形参是实参的深拷贝
    v[0] = 'X';                            // 改的是副本
}

int main() {
    // 1. 深拷贝：拷贝后两个对象互不影响
    MyString s1("hello");
    MyString s2 = s1;                      // 拷贝构造
    CHECK(s2.size() == s1.size() && std::strcmp(s1.c_str(), s2.c_str()) == 0);
    s2[0] = 'X';                           // 通过可写访问改 s2
    CHECK(s1[0] == 'h' && s2[0] == 'X');   // s1 纹丝不动 = 深拷贝
    std::printf("1. 深拷贝互不影响：s1=%s s2=%s\n", s1.c_str(), s2.c_str());

    // 2. 拷贝赋值 + 自赋值安全
    MyString s3("abc");
    MyString s4;
    s4 = s3;                               // 拷贝赋值
    MyString& alias = s3;
    s3 = alias;                            // 自赋值（用别名绕过编译器优化）
    CHECK(std::strcmp(s3.c_str(), "abc") == 0);
    MyString a("A"), b("B"), c("C");
    a = b = c;                             // 链式赋值：operator= 返回引用
    CHECK(a[0] == 'C' && b[0] == 'C');
    std::printf("2. 自赋值与链式赋值安全\n");

    // 3. 传值不影响原对象；按值返回无泄漏
    MyString origin("keep");
    take_by_value(origin);
    CHECK(origin[0] == 'k');
    MyString g = make_greeting();
    CHECK(std::strcmp(g.c_str(), "greeting") == 0);
    std::printf("3. 传值/返回：副本可改、原件不变、无泄漏\n");

    // 4. 容器内存放：vector 扩容时的拷贝也是深拷贝
    std::vector<MyString> v;
    v.push_back(MyString("one"));
    v.push_back(s1);
    v[1][0] = 'H';
    CHECK(s1[0] == 'h' && v[1][0] == 'H');
    std::printf("4. 容器内拷贝仍为深拷贝\n");

    std::printf("ALL TESTS PASSED (%d 项断言)\n", passed);
    return 0;
}
