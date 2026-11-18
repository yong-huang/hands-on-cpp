// test_smart.cpp —— 智能指针自测：手写 SharedPtr 全生命周期计数 + unique_ptr 特性
// 编译带 -fsanitize=address：全部断言通过且 ASan 零报告退出，才算过。
#include <cstdio>
#include <memory>
#include <utility>
#include "my_shared_ptr.h"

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
    // 1. 构造：计数 1，解引用可用
    MySharedPtr<int> p(new int(42));
    CHECK(p.use_count() == 1 && p.get() != nullptr && *p == 42);
    std::printf("1. 构造：use_count=%d *p=%d\n", p.use_count(), *p);

    // 2. 拷贝：共享资源，计数 +1；副本析构 -1
    {
        MySharedPtr<int> q = p;
        CHECK(p.use_count() == 2 && q.use_count() == 2);
    }
    CHECK(p.use_count() == 1);
    std::printf("2. 拷贝 +1，副本析构 -1：现在 use_count=%d\n", p.use_count());

    // 3. 拷贝赋值：释放旧资源、共享新资源；自赋值安全
    MySharedPtr<int> r(new int(7));
    r = p;
    CHECK(p.use_count() == 2 && *r == 42);      // r 的旧资源（计数 1）已被正确释放
    MySharedPtr<int>& alias = r;
    r = alias;                                  // 自赋值：计数必须不变
    CHECK(p.use_count() == 2 && r.use_count() == 2);
    std::printf("3. 拷贝赋值与自赋值安全\n");

    // 4. 移动：窃取资源、源置空（计数不变）
    MySharedPtr<int> m = std::move(r);
    CHECK(r.get() == nullptr && r.use_count() == 0);
    CHECK(m.get() == p.get() && m.use_count() == 2);
    std::printf("4. 移动后源置空：r=%p m=%p（m 与 p 共享）\n",
                reinterpret_cast<void*>(r.get()), reinterpret_cast<void*>(m.get()));

    // 5. reset 与析构路径
    m.reset();
    CHECK(m.use_count() == 0 && m.get() == nullptr && p.use_count() == 1);
    std::printf("5. reset：m 归零，p 计数回到 %d\n", p.use_count());

    // 6. 箭头与解引用：行为像指针
    struct Point { int v = 5; int doubled() const { return v * 2; } };
    MySharedPtr<Point> pp(new Point());
    CHECK(pp->v == 5 && pp->doubled() == 10 && (*pp).v == 5);
    std::printf("6. operator->/operator* 正常\n");

    // 7. unique_ptr：移动后置空（独占所有权的移交）
    std::unique_ptr<int> u1(new int(11));
    std::unique_ptr<int> u2 = std::move(u1);
    CHECK(u1 == nullptr && u2 && *u2 == 11);
    std::printf("7. unique_ptr 移动后置空：u1=%s *u2=%d\n",
                u1 == nullptr ? "nullptr" : "非空", *u2);

    // 8. 零开销验证：智能指针不多花一个字节的控制内存（unique_ptr 与裸指针同尺寸）
    static_assert(sizeof(std::unique_ptr<int>) == sizeof(int*),
                  "unique_ptr 与裸指针同尺寸（零开销）");
    static_assert(sizeof(std::shared_ptr<int>) == 2 * sizeof(void*),
                  "shared_ptr 是两个指针（对象指针 + 控制块指针）");
    std::printf("8. 零开销：sizeof(unique_ptr<int>)=%zu sizeof(shared_ptr<int>)=%zu\n",
                sizeof(std::unique_ptr<int>), sizeof(std::shared_ptr<int>));

#ifdef TRY_COPY_UNIQUE
    std::unique_ptr<int> bad = u2;   // ❌ 拷贝构造已被 delete：独占所有权不可复制
#endif
    std::printf("ALL TESTS PASSED (%d 项断言)\n", passed);
    return 0;
}
