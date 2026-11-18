// math_utils.cpp —— 符号的诞生地：本文件编译出的 .o 持有 add 与 g_calls 的实现体
#include "math_utils.h"

int g_calls = 0;  // 定义：全局变量在此分配存储，符号对外可见（external linkage）

static int secret_offset() {  // static：文件私有（internal linkage），不进对外符号表
    return 100;
}

int add(int a, int b) {
    ++g_calls;
    return a + b + secret_offset();  // 调用 static 函数：只在编译本文件时可见
}
