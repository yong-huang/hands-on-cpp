#include <stdio.h>          /* printf —— 崩溃前后各说一句话 */
#include <stdlib.h>         /* NULL —— 空指针常量的标准出处 */

void do_write(int *p) {     /* 肇事函数：对调用方传来的指针写入 */
    *p = 42;                /* ← 崩溃在这行：p 是 NULL，写入地址 0x0 */
}

int main(void) {
    int *p = NULL;          /* 起因：指针没有指向任何合法内存 */
    printf("about to crash: p=%p\n", (void *)p);
    do_write(p);            /* 把 NULL 一路传进 do_write */
    printf("这行永远不会执行\n");   /* main 的下一行，永远等不到 */
    return 0;
}
