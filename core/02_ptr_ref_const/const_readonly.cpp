// const_readonly.cpp —— const 矩阵的合法侧：声明从右往左读
// const int* p    → "指向 const int 的指针"：所指之物只读，指针可改指向
// int* const p    → "const 指针指向 int"：指针本身只读，所指之物可写
// const int* const p → 两者都只读
#include <cstdio>
#include <type_traits>

int main() {
    int x = 1;
    const int* cpi = &x;         // 低层 const：const 修饰的是 *cpi（所指之物）
    int* const cpc = &x;         // 顶层 const：const 修饰的是 cpc 本身（指针变量）
    const int* const cpcpi = &x; // 双层都锁

    *cpc = 2;                    // ✅ 顶层 const 不限制所指之物，可写
    int z = *cpi;                // ✅ 读永远合法
    std::printf("x=%d z=%d *cpcpi=%d\n", x, z, *cpcpi);

    // 顶层/低层 const 用 type traits 精确验证（static_assert 编译期即断言）
    static_assert(!std::is_const_v<decltype(cpi)>,  "const int* 的指针本身不是 const");
    static_assert(std::is_const_v<decltype(cpc)>,   "int* const 的指针本身是 const（顶层）");

    // 引用是别名：sizeof 跟随被别名对象，而不是跟指针一样固定 8 字节
    int& r = x;
    const int& crc = x;
    static_assert(sizeof(int&) == sizeof(int), "sizeof(引用) == sizeof(被别名对象)");
    r = 3;                       // ✅ 通过非 const 引用写
    std::printf("x=%d sizeof(r)=%zu sizeof(int*)=%zu\n", x, sizeof(r), sizeof(int*));
    (void)crc;
    return 0;
}
