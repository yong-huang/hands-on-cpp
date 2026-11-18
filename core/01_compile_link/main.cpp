// main.cpp —— 只有声明和调用；实现体在哪、怎么接上，是链接器的事
#include <cstdio>
#include "math_utils.h"

int main() {
    std::printf("add(1,2)  = %d (g_calls=%d)\n", add(1, 2), g_calls);
    std::printf("twice(21) = %d (inline，定义随头文件进入本编译单元)\n", twice(21));
    return 0;
}
