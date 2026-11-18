// trio.cpp —— overload / override / hiding 三合一对照：同名字函数，三种机制三种结果
#include <cstdio>

struct Base {
    void g() { std::printf("  Base::g（非虚）\n"); }          // 非虚：经基类访问走静态绑定
    virtual void f() { std::printf("  Base::f\n"); }
    void work(int) { std::printf("  work(int)\n"); }          // 重载族：同名不同参
    void work(double) { std::printf("  work(double)\n"); }
    void work(int, int) { std::printf("  work(int, int)\n"); }
};

struct Derived : Base {
    // hiding：同名同签名但基类函数非虚 → 派生类版本"遮住"基类版本（不是重写）
    void g() { std::printf("  Derived::g（隐藏了 Base::g）\n"); }

    // override：基类函数虚 + 同签名 → 动态绑定，这是真正的重写
    void f() override { std::printf("  Derived::f（重写了虚函数 Base::f）\n"); }

    // 不写 using 的话，本类的 work(int,int) 会把基类全部 work 重载一起隐藏；
    // using 把基类重载族放回作用域，overload 才能跨层工作
    using Base::work;
    void work(int, int) { std::printf("  Derived::work(int, int)\n"); }
};

struct Leaf final : Derived {         // final：禁止再被继承
    void f() override { std::printf("  Leaf::f\n"); }
};

int main() {
    std::printf("-- hiding：同名同签名、基类非虚 --\n");
    Derived d;
    Base& rb = d;
    d.g();                            // 经派生对象访问 → Derived::g
    rb.g();                           // 经基类引用访问 → Base::g（静态绑定按引用类型！）
    std::printf("  （同一个对象，两条路径两种结果——这就是 hiding 与 override 的分水岭）\n");

    std::printf("-- override：虚函数 + 同签名，动态绑定 --\n");
    d.f();                            // → Derived::f
    rb.f();                           // → Derived::f（虚：按动态类型查表，见项目 7）

    std::printf("-- overload：同名不同参，编译期按实参选型 --\n");
    d.work(1);                        // → work(int)
    d.work(1.5);                      // → work(double)
    d.work(1, 2);                     // → Derived::work(int, int)（离调用者最近的重载）

    std::printf("-- final：封死进一步重写/继承 --\n");
    Leaf leaf;
    Base& rleaf = leaf;
    rleaf.f();                        // → Leaf::f（到此为止：Leaf 是 final，f 不能再被重写）
    std::printf("结论：overload 看参数（编译期），override 看虚表（运行期），hiding 看访问路径\n");
    return 0;
}
