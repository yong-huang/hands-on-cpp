#include <stdio.h>

void touch(int *p) {
    *p = 7;                 /* ← 崩溃：p 的值是调用方栈上的遗留字节 */
}

int main(void) {
    int *p;                 /* 未初始化：gcc -Wall 早就警告过它 */
    printf("demo_uninit: p=%p（值不可信）\n", (void *)p);
    touch(p);
    return 0;
}
