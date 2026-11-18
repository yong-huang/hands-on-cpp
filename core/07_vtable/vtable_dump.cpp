// vtable_dump.cpp —— 打印法解剖：每个对象的 vptr、每类一份的 vtable、虚表项就是实现地址
// 打印法使用 *(void**)&obj 读首 8 字节，属实现层窥视（教学演示用，标准不承诺布局）。
#include <cstdio>

struct Base {
    virtual void f() { std::printf("  Base::f\n"); }
    virtual void g() { std::printf("  Base::g\n"); }
    virtual ~Base() = default;
};

struct Derived1 : Base {
    void f() override { std::printf("  Derived1::f\n"); }   // 只覆盖 f，g 继承
};

struct Derived2 : Base {
    void f() override { std::printf("  Derived2::f\n"); }
    void g() override { std::printf("  Derived2::g\n"); }   // f、g 都覆盖
};

using Vfn = void (*)(void*);   // 成员函数经 vtable 调用时的形态（单继承无 this 调整）

static void dump(const char* tag, void* obj) {
    void* vptr = *reinterpret_cast<void**>(obj);            // 对象首 8 字节 = vptr
    void** vtbl = reinterpret_cast<void**>(vptr);           // vtable：函数指针数组
    std::printf("%s vptr=%p  vtbl[0]=%p  vtbl[1]=%p\n", tag, vptr, vtbl[0], vtbl[1]);
}

int main() {
    std::printf("-- 每对象一个 vptr，每类一份 vtable --\n");
    Derived1 d1a, d1b;
    Derived2 d2;
    dump("d1a", &d1a);
    dump("d1b", &d1b);
    dump("d2 ", &d2);

    const bool same_class_same_vptr =
        *reinterpret_cast<void**>(&d1a) == *reinterpret_cast<void**>(&d1b);
    const bool diff_class_diff_vptr =
        *reinterpret_cast<void**>(&d1a) != *reinterpret_cast<void**>(&d2);
    if (!same_class_same_vptr || !diff_class_diff_vptr) {
        std::fprintf(stderr, "断言失败：vptr 的类级共享/区分不符合预期\n");
        return 1;
    }
    std::printf("  断言通过：同类型对象 vptr 相同（表共享），不同类型 vptr 不同\n");

    std::printf("-- 虚表项就是各自的实现地址（经 vtable 调用验证行为）--\n");
    void** t1 = *reinterpret_cast<void***>(&d1a);
    void** t2 = *reinterpret_cast<void***>(&d2);
    std::printf("d1a vtbl[0] 调用 →");                        // 预期 Derived1::f
    reinterpret_cast<Vfn>(t1[0])(&d1a);
    std::printf("d1a vtbl[1] 调用 →");                        // 预期 Base::g（继承未覆盖）
    reinterpret_cast<Vfn>(t1[1])(&d1a);
    std::printf("d2  vtbl[0] 调用 →");                        // 预期 Derived2::f
    reinterpret_cast<Vfn>(t2[0])(&d2);
    std::printf("d2  vtbl[1] 调用 →");                        // 预期 Derived2::g
    reinterpret_cast<Vfn>(t2[1])(&d2);
    if (t1[0] == t2[0] || t1[1] == t2[1]) {
        std::fprintf(stderr, "断言失败：两个派生类的虚表项不应相同\n");
        return 1;
    }
    std::printf("  断言通过：Derived1 与 Derived2 的虚表项互不相同（各自实现）\n");
    return 0;
}
