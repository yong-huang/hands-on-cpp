#include <stdio.h>
#include <stdlib.h>         /* malloc/free */
#include <string.h>         /* memset */

/* 悬垂指针（必然崩的版本）：
   1MB 大于 glibc 的 mmap 阈值（默认 128KB），分配走 mmap、free 走 munmap ——
   页面当场还给内核，free 后再读必然 SIGSEGV，si_addr 落在已撤销的映射区 */
int main(void) {
    size_t big = 1 << 20;                       /* 1MB */
    char *buf = malloc(big);
    memset(buf, 'A', big);                      /* 写满，确保页面真实落地 */
    printf("dangling_big: buf=%p（%zu 字节已写满 'A'）\n", (void *)buf, big);
    free(buf);                                  /* munmap：映射撤销 */
    printf("dangling_big: 已 free —— 大块直接 munmap，页表项已撤销\n");
    printf("dangling_big: 再读第一个字节 = %d\n", buf[0]);   /* ← 崩溃点：读已撤销的页 */
    return 0;
}
