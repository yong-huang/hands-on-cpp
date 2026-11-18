// offset.cpp —— 多重继承的 this 调整：Derived* 转 Base2* 时地址真的会变
// 布局：Derived = [ B1 子对象 ][ B2 子对象 ]，转哪个基类指针就用哪个子对象的地址。
#include <cstdio>
#include <cstddef>

struct Base1 {
    long x1 = 1;
    void who() const { std::printf("  Base1::who  this=%p\n", reinterpret_cast<const void*>(this)); }
};

struct Base2 {
    long x2 = 2;
    void who() const { std::printf("  Base2::who  this=%p\n", reinterpret_cast<const void*>(this)); }
};

struct Multi : Base1, Base2 {};

int main() {
    Multi m;
    auto* p1 = static_cast<Base1*>(&m);
    auto* p2 = static_cast<Base2*>(&m);
    const auto addr_m  = reinterpret_cast<uintptr_t>(&m);
    const auto addr_p1 = reinterpret_cast<uintptr_t>(p1);
    const auto addr_p2 = reinterpret_cast<uintptr_t>(p2);

    std::printf("&m        = %p\n", reinterpret_cast<void*>(&m));
    std::printf("as Base1* = %p\n", p1);
    std::printf("as Base2* = %p\n", p2);

    // 断言：Base2 子对象紧跟在 Base1 子对象之后（偏移 = sizeof(Base1)）
    const long off2 = static_cast<long>(addr_p2 - addr_m);
    if (addr_p1 != addr_m || off2 != static_cast<long>(sizeof(Base1))) {
        std::fprintf(stderr, "断言失败：Base2 子对象偏移应为 %zu，实测 %ld\n",
                     sizeof(Base1), off2);
        return 1;
    }
    std::printf("断言通过：Base1* 同址；Base2* 偏移 +%ld 字节（= sizeof(Base1)）\n", off2);

    // 通过基类指针调成员函数：编译器把 this 调整到对应子对象
    std::printf("通过基类指针调用，观察各自收到的 this：\n");
    p1->who();
    p2->who();
    std::printf("结论：一句 static_cast 背后是地址算术——这就是多重继承的指针调整\n");
    return 0;
}
