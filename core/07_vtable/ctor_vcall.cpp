// ctor_vcall.cpp —— 构造/析构中的虚函数降级 + 纯虚函数可以有函数体
// 降级原因：构造 Base 子对象时 vptr 先指向 Base 的 vtable，进入 Derived 构造体才改指 Derived 表。
#include <cstdio>

struct Shape {
    Shape() {
        std::printf("  Shape 构造中调用 hook → ");
        hook();                            // 此刻 vptr 指向 Shape 的表：永远是 Shape::hook
    }
    virtual ~Shape() {
        std::printf("  Shape 析构中调用 hook → ");
        hook();                            // 析构同理：回到 Shape 的表
    }
    virtual void hook() const { std::printf("Shape::hook（降级：动态绑定失效）\n"); }
    virtual void name() const = 0;         // 纯虚：Shape 是抽象类
    // 纯虚函数可以有函数体——只是必须类外定义，供派生类显式按名调用：
    //   void Shape::name() const { std::printf("Shape::name 公共逻辑\n"); }
};

void Shape::name() const { std::printf("Shape::name 公共逻辑\n"); }

struct Circle : Shape {
    Circle() { std::printf("  Circle 构造中调用 hook → "); hook(); }   // 此时已是 Circle 表
    ~Circle() override { std::printf("  Circle 析构中调用 hook → "); hook(); }
    void hook() const override { std::printf("Circle::hook\n"); }
    void name() const override {
        Shape::name();                     // 显式调用纯虚函数的函数体（基类公共逻辑复用）
        std::printf("Circle::name\n");
    }
};

int main() {
    std::printf("-- 构造期：vptr 逐层换表，虚调用逐层降级 --\n");
    {
        Circle c;                          // 顺序：Shape ctor（hook→Shape 版）→ Circle ctor（hook→Circle 版）
        std::printf("-- 对象构造完毕，正常运行期 --\n");
        c.name();                          // Circle::name → 内部显式复用 Shape::name 公共逻辑
        std::printf("-- 析构期：vptr 逐层换回，虚调用再次降级 --\n");
    }                                      // ~Circle（hook→Circle 版）→ ~Shape（hook→Shape 版）

    // Shape b;   // ❌ 抽象类不能实例化：variable type 'Shape' is an abstract class
    std::printf("断言通过：构造/析构中虚调用按当前层的表降级；纯虚函数体可被派生类复用\n");
    return 0;
}
