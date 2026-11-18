#include <stdio.h>          /* printf */
#include <stdlib.h>         /* NULL */

/* 肇事函数：对调用方传来的指针写入 */
void do_write(int *p) {
    *p = 42;                /* SIGSEGV：写地址 0x0，信号编号 11 */
}

int main(void) {
    int *p = NULL;
    printf("crash_a: p=%p，马上去踩\n", (void *)p);
    do_write(p);
    printf("永远不会执行\n");
    return 0;
}
