#include <stdio.h>

/* 未初始化指针：值 = 栈槽里的遗留字节，每次运行可能不同 */
void touch(int *p) {
    *p = 5;                 /* ← 崩溃点：p 是栈上的遗留垃圾 */
}

int main(void) {
    int *p;                 /* 未初始化 —— gcc -Wall 会点名 */
    printf("wild_uninit: p=%p（遗留字节，值不可信）\n", (void *)p);
    touch(p);
    return 0;
}
