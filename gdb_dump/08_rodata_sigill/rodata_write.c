#include <stdio.h>          /* printf */

/* 写字符串字面量：字面量在 .rodata（只读段），写入触发权限型 SIGSEGV */
int main(void) {
    char *s = "core dump rocks";        /* 指向 .rodata 里的只读字面量 */
    printf("rodata_write: s=%p，内容 \"%s\"\n", (void *)s, s);
    printf("rodata_write: 尝试把首字符改成 'X'\n");
    s[0] = 'X';                         /* ← 崩溃：写只读页，SEGV_ACCERR */
    printf("永远不会执行: %s\n", s);
    return 0;
}
