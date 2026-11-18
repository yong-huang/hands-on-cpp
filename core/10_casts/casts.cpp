// casts.cpp —— 四种 cast 各司其职 + dynamic_cast 两条失败路径
#include <cstdio>
#include <typeinfo>

struct Animal { virtual ~Animal() = default; virtual void speak() { std::printf("...\n"); } };
struct Dog : Animal { void speak() override { std::printf("汪\n"); } void fetch() { std::printf("捡球\n"); } };
struct Cat : Animal { void speak() override { std::printf("喵\n"); } };

int main() {
    Dog d;
    Animal* pa = &d;

    // static_cast：编译期确定的良性转换（上行安全；下行要自己保证类型正确）
    Dog* pd1 = static_cast<Dog*>(pa);           // ✅ 下行：这里确实指向 Dog
    pd1->fetch();

    // dynamic_cast：运行期查 RTTI（机制同项目 7 的虚表：类型信息挂在 vtable 旁）
    if (auto* pd2 = dynamic_cast<Dog*>(pa)) pd2->fetch();   // ✅ 指针版失败返回 nullptr
    if (dynamic_cast<Cat*>(pa) == nullptr)
        std::printf("dynamic_cast<Dog*> 对 Cat 期望 → nullptr（指针版失败路径）\n");
    try {
        (void)dynamic_cast<Cat&>(*pa);          // 引用版失败抛 std::bad_cast
        std::printf("不应到达\n");
    } catch (const std::bad_cast& e) {
        std::printf("dynamic_cast<Cat&> 对 Dog → 抛 std::bad_cast（引用版失败路径）\n");
    }

    // const_cast：去 const 只在"对象本身可写"时合法（去真 const 是 UB，见 const_ub 单独演示）
    const int config = 42;
    const int* pc = &config;
    int* p_mutable_view = const_cast<int*>(pc); // 此处仅观察，不写——写它才是 UB
    std::printf("const_cast 后读值：%d（只读不改，写真 const 是 UB）\n", *p_mutable_view);
    int writable = 7;
    const int* cw = &writable;
    *const_cast<int*>(cw) = 8;                  // ✅ 对象本身可写：合法且生效
    std::printf("const_cast 写回原可写对象：%d\n", writable);

    // reinterpret_cast：纯位重解释（不转换值、不检查）——用于与硬件/ABI 打交道
    long addr_bits = reinterpret_cast<long>(&writable);
    Animal* back = reinterpret_cast<Animal*>(reinterpret_cast<void*>(pa));  // 绕道往返
    back->speak();
    std::printf("reinterpret_cast 得到的地址位型：%#lx（与 &writable 一致）\n", addr_bits);

    // C 风格 (T)x：能做 static/dynamic（不含）/const/reinterpret 的一切，看不出意图——禁用
    Dog* pd_c = (Dog*)pa;
    pd_c->fetch();
    std::printf("C 风格 (Dog*)pa 也能编译——但抹掉了转换意图与安全性检查\n");
    return 0;
}
