#include <stdio.h>          /* printf */
#include <stdlib.h>         /* exit */
#include <string.h>         /* memset */
#include <sys/mman.h>       /* mmap/mprotect */

/* 野跳转：跳进一段"全零字节"的可执行页 —— arm64 上 0x00000000 是未定义
   指令（UDF），CPU 拒绝执行 → SIGILL（非法指令），与 SIGSEGV 是两种死法 */
int main(void) {
    void *page = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (page == (void *)-1) { perror("mmap"); exit(1); }
    memset(page, 0x00, 4096);                       /* 全零 = arm64 未定义指令 */
    mprotect(page, 4096, PROT_READ | PROT_EXEC);    /* 允许执行，才能走到取指那步 */
    printf("sigill_jump: page=%p 已填充全零并开 RX，即将跳进去\n", page);
    ((void (*)(void))page)();                       /* ← 崩溃：pc 落在匿名页，SIGILL */
    printf("永远不会执行\n");
    return 0;
}
