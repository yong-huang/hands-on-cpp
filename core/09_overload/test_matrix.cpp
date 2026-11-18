// test_matrix.cpp —— Matrix 运算符全套单测：+ / *（双方向）/ [] / ++（前置后置）/ << / ==
// 编译带 -fsanitize=address：全部断言通过且 ASan 零报告退出。
#include <cstdio>
#include <sstream>

#include "matrix.h"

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
    Matrix a(2, 3, 1.0);                   // 6 个元素全 1
    Matrix b(2, 3, 2.0);

    // 1. operator+：结果为新对象，a/b 不变
    Matrix c = a + b;
    CHECK(c[0] == 3.0 && a[0] == 1.0 && b[0] == 2.0);
    std::printf("1. c = a + b：c[0]=%.0f，a、b 不变\n", c[0]);

    // 2. 标量乘两个方向（double 在左只能靠自由函数）
    Matrix m1 = a * 3.0;
    Matrix m2 = 3.0 * a;
    CHECK(m1[0] == 3.0 && m2[0] == 3.0);
    std::printf("2. a*3 与 3*a 都成立（双方向自由函数）\n");

    // 3. 下标可写
    c[0] = 10;
    CHECK(c[0] == 10.0);
    std::printf("3. operator[] 可写：c[0]=%.0f\n", c[0]);

    // 4. 前置 ++：返回加 1 后的自己；后置 ++：返回加 1 前的旧值
    Matrix d(1, 2, 5.0);
    Matrix& pre = ++d;                     // 前置：引用同一对象
    CHECK(&pre == &d && d[0] == 6.0);
    Matrix post = d++;                     // 后置：post 拿到旧值（6），d 变 7
    CHECK(post[0] == 6.0 && d[0] == 7.0);
    std::printf("4. 前置返回自身(%.0f)，后置返回旧值(%.0f)、自身变(%.0f)\n",
                pre[0], post[0], d[0]);

    // 5. operator== 与 operator<<
    Matrix e(1, 2, 7.0);
    CHECK(d == e);
    std::ostringstream os;
    os << e;
    CHECK(os.str() == "[7 7]");
    std::printf("5. == 相等断言；<< 输出 \"%s\"\n", os.str().c_str());

    // 6. 链式：+ 与 * 组合（惯用法保证表达式自然可读）
    Matrix f = (a + b) * 2.0 + 1.0 * a;
    CHECK(f[0] == 7.0);                    // (1+2)*2 + 1 = 7
    std::printf("6. 组合表达式 (a+b)*2 + 1*a → %.0f（与手算一致）\n", f[0]);

    std::printf("ALL TESTS PASSED (%d 项断言)\n", passed);
    return 0;
}
