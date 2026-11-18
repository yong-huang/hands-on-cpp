// diamond.cpp —— 菱形继承非虚版（两份基类子对象）vs 虚继承版（共享一份）
// 非虚版：D = [ B::A ][ C::A ]，a_member 出现两次，访问必须指明走哪条路
// 虚继承版：B/C 以 virtual 继承 A，D 只有一份 A 子对象，虚基放在对象尾部共享
#include <cstdio>
#include <cstddef>

struct A { long a_member = 0; };

struct B : A {};            // 非虚：B 内嵌一份完整 A
struct C : A {};            // 非虚：C 又内嵌一份
struct D : B, C {};         // 菱形顶点：两份 A

struct VB : virtual A {};   // 虚继承：B 记录"A 在哪"而不内嵌
struct VC : virtual A {};
struct VD : VB, VC {};      // 虚菱形：共享一份 A

int main() {
    std::printf("-- 非虚菱形：两份 A 子对象 --\n");
    D d;
    d.B::a_member = 1;      // ❌ 直接写 d.a_member 会报错：
                            //    non-static member 'a_member' found in multiple
                            //    base-class subobjects of type 'A'
    d.C::a_member = 2;      //    必须用作用域指明改哪一份
    const auto addr_b = reinterpret_cast<uintptr_t>(&d.B::a_member);
    const auto addr_c = reinterpret_cast<uintptr_t>(&d.C::a_member);
    std::printf("sizeof(D)=%zu（B::A 8 + C::A 8，两份）\n", sizeof(D));
    std::printf("  &d.B::a_member=%p  &d.C::a_member=%p（地址不同 = 真有两份）\n",
                reinterpret_cast<void*>(addr_b), reinterpret_cast<void*>(addr_c));
    if (addr_b == addr_c || d.B::a_member + d.C::a_member != 3) {
        std::fprintf(stderr, "断言失败：非虚版应有两份独立 A 子对象\n");
        return 1;
    }
    std::printf("  断言通过：两份独立存储，改一份不影响另一份（现在 B 路=%ld C 路=%ld）\n",
                d.B::a_member, d.C::a_member);

    std::printf("-- 虚继承菱形：一份共享 A 子对象 --\n");
    VD vd;
    vd.a_member = 3;        // ✅ 虚继承后无二义：全对象只有这一份
    const auto addr_v = reinterpret_cast<uintptr_t>(&vd.a_member);
    std::printf("sizeof(VD)=%zu（一份 A + 两个虚基定位信息，比非虚版多）\n", sizeof(VD));
    std::printf("  &vd.a_member=%p  只有一份，B/C 路径访问都落在它上\n",
                reinterpret_cast<void*>(addr_v));
    vd.VB::a_member = 30;   // 经 B 路径访问
    if (vd.a_member != 30) {
        std::fprintf(stderr, "断言失败：虚继承下 B/C 路径应访问同一份 A\n");
        return 1;
    }
    std::printf("  断言通过：改 VB 路径后 a_member=%ld（C 路径看到的是同一份）\n", vd.a_member);
    std::printf("结论：虚继承把'两份数据二义性'换成'一份共享 + 定位开销'\n");
    return 0;
}
