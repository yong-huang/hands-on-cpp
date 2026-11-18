#include <stdio.h>      /* printf */
#include <stdlib.h>     /* malloc/free */

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);   /* 无缓冲：abort 前把每句话都落袋 */
    char *p = malloc(64);
    printf("p = %p（64 字节）\n", (void *)p);
    printf("第一次 free：正常入库 tcache\n");
    free(p);
    printf("第二次 free：同一块再交一次 —— tcache key 检测即将触发\n");
    free(p);                            /* ← glibc 检测到 double free → abort */
    printf("永远不会执行\n");
    return 0;
}
