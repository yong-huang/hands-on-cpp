#include <stdio.h>

/* 带参数的无限递归：每帧带 buf 让栈消耗可见，n 是"案发时的深度计" */
static void recurse(int n) {
    char buf[256];              /* 每帧多吃 256 字节 */
    buf[0] = (char)n;           /* 用一下 buf，避免被优化掉 */
    recurse(n + 1);             /* ← 栈耗尽时，崩溃在"最深那一帧" */
}

int main(void) {
    recurse(0);
    return 0;
}
