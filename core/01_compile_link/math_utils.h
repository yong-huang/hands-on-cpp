// math_utils.h —— 声明与定义分离：头文件只放"是什么"，实现体放 .cpp
#pragma once  // 防止同一编译单元重复包含（等价写法：#ifndef include guard）

extern int g_calls;      // extern 声明：变量在别处定义，链接期把两处绑定到同一份存储

int add(int a, int b);   // 函数声明：告诉编译器"存在这样的函数"，实现体在 math_utils.cpp

inline int twice(int x) {  // inline：允许定义出现在多个编译单元（链接器取其一）
    return x * 2;
}
