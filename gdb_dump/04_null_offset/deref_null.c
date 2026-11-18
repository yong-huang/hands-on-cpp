#include <stdio.h>          /* printf */
#include <stdlib.h>         /* NULL */

/* 直接解引用：踩地址 0x0，si_addr 将是 0x0 —— NULL 系崩溃的"基准面" */
void set_hp(int *hp) {
    *hp = 1;                /* ← 崩溃：写入 NULL */
}

int main(void) {
    int *hp = NULL;
    printf("deref_null: hp=%p\n", (void *)hp);
    set_hp(hp);
    return 0;
}
