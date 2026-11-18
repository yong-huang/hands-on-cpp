#include <stdio.h>      /* printf/perror */
#include <stdlib.h>     /* malloc/free */

/* 两种死法：null = malloc 失败未检查 → 解引用 NULL（有 core）
           leak = 持续泄漏 → cgroup OOM Killer 击杀（无 core） */
int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    char mode = (argc > 1) ? argv[1][0] : 'n';

    if (mode == 'n') {
        printf("null 模式：申请 1GB，失败返回 NULL\n");
        char *p = malloc(1UL << 30);
        if (p == NULL) {
            printf("malloc 返回 NULL——检查缺失，接下来解引用它\n");
        }
        printf("触碰 p[0]（NULL 检查缺失的代价）\n");
        p[0] = 'X';                     /* ← 崩溃：SIGSEGV，NULL 家族 */
        printf("永远不会执行\n");
        return 0;
    }

    /* leak 模式：每轮 32MB 真实写入，直到被 OOM Killer 击杀 */
    for (int round = 1;; round++) {
        char *blk = malloc(32UL << 20);
        if (blk == NULL) {
            printf("round %d: malloc 返回 NULL（内存耗尽的另一面）\n", round);
            return 1;
        }
        memset(blk, 1, 32UL << 20);     /* 真实触碰：强迫内核兑现物理页 */
        printf("round %d: 已占 32MB\n", round);
    }
}
