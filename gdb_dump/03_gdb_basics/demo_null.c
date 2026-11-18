#include <stdio.h>          /* printf */
#include <stdlib.h>         /* NULL */

void set_flag(int *flag) {
    *flag = 1;              /* ← 崩溃：写入 NULL，信号 SIGSEGV */
}

int main(void) {
    int *flag = NULL;
    printf("demo_null: flag=%p\n", (void *)flag);
    set_flag(flag);
    return 0;
}
