// alias.cpp —— 指针 vs 引用三大区别：可空、可改指向、到达需解引用；引用是别名
#include <cstdio>

void inc_ref(int& r)  { ++r; }          // 引用参数：调用侧干净，语义上不可传"空"
void inc_ptr(int* p)  { if (p) ++*p; }  // 指针参数：必须判空（p 可能是 nullptr）

int main() {
    int x = 1;
    int& r = x;   // 引用定义即初始化（别名没有"晚点再绑定"）
    int* p = &x;  // 指针存地址，可以晚点赋值

    r = 5;        // 通过别名写 x——这不是"改绑"，写的就是 x 本身
    std::printf("x=%d  &x=%p  &r=%p  （两个地址相同 = 别名）\n",
                x, (void*)&x, (void*)&r);

    p = nullptr;  // ✅ 指针可以是空
    // int& r2;   // ❌ declaration of reference variable 'r2' requires initializer
    int y = 9;
    p = &y;       // ✅ 指针可以改指向 y
    // &r = &y;   // ❌ 引用不可改绑：这句是给 x 赋值 9，不是让 r 改绑 y

    inc_ref(x);   // 引用风格：调用侧只见变量
    inc_ptr(&x);  // 指针风格：调用侧暴露 &，函数内要判空
    std::printf("x=%d sizeof(x)=%zu sizeof(r)=%zu sizeof(p)=%zu\n",
                x, sizeof(x), sizeof(r), sizeof(p));
    return 0;     // sizeof(r)==4 跟随 x；sizeof(p)==8 是地址本身的尺寸
}
