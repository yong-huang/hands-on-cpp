// test_vtable.cpp —— sizeof 布局断言：vptr 每对象一个、每类一份、不随虚函数个数增长
#include <cstdio>

struct Empty {};
struct OneVirtual { virtual void a(); };
struct TwoVirtual { virtual void a(); virtual void b(); };
struct FourVirtual { virtual void a(); virtual void b(); virtual void c(); virtual void d(); };
struct WithData { virtual void a(); long x; };    // vptr(8) + long(8)
struct DerivedFromOne : OneVirtual { };           // 继承：共用基类子对象的 vptr 槽位
struct DerivedPlus : OneVirtual { long x; };      // 继承 + 自有数据

void OneVirtual::a() {}
void TwoVirtual::a() {}
void TwoVirtual::b() {}
void FourVirtual::a() {}
void FourVirtual::b() {}
void FourVirtual::c() {}
void FourVirtual::d() {}
void WithData::a() {}

// 布局断言（Apple arm64 实测，指针 8 字节对齐）
static_assert(sizeof(Empty) == 1,          "空类占 1 字节（保证对象地址唯一）");
static_assert(sizeof(OneVirtual) == 8,     "有虚函数 → 一个 vptr（8 字节）");
static_assert(sizeof(TwoVirtual) == 8,     "两个虚函数仍 8 字节：vtable 在类级，对象只存一个 vptr");
static_assert(sizeof(FourVirtual) == 8,    "四个虚函数仍 8 字节");
static_assert(sizeof(WithData) == 16,      "vptr(8) + long(8)");
static_assert(sizeof(DerivedFromOne) == 8, "派生类与基类共享同一个 vptr 槽位");
static_assert(sizeof(DerivedPlus) == 16,   "继承虚函数不增加对象尺寸");

int main() {
    std::printf("sizeof: Empty=%zu OneVirtual=%zu TwoVirtual=%zu FourVirtual=%zu\n",
                sizeof(Empty), sizeof(OneVirtual), sizeof(TwoVirtual), sizeof(FourVirtual));
    std::printf("sizeof: WithData=%zu DerivedFromOne=%zu DerivedPlus=%zu\n",
                sizeof(WithData), sizeof(DerivedFromOne), sizeof(DerivedPlus));
    std::printf("断言通过：vptr 每对象一个（8 字节），vtable 每类一份（个数再多也不进对象）\n");
    return 0;
}
