#include <stdio.h>      /* printf */
#include <stdlib.h>     /* malloc/free */
#include <string.h>     /* strcpy */

/* 无缓冲：让 A/B/C/D 各时序的自述在崩溃前全部落袋（项目 4 教训） */
struct pair {
    long id;
    char data[8];       /* 尺寸 16：与相邻 chunk 紧挨着 */
};

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    char *a = malloc(16);                   /* 肇事缓冲：小堆块，紧邻邻居 */
    char *b = malloc(16);                   /* 邻居：稍后在这里被灾难波及 */
    printf("A: a=%p b=%p（相邻堆块）\n", (void *)a, (void *)b);
    strcpy(a, "aaaa"); strcpy(b, "bbbb");
    printf("B: 越界前 b 前 8 字节 = %s\n", b);

    memset(a, 'A', 40);                     /* ← 案发行：请求 16 字节但可用区只有 24
                                                   （最小 chunk 32B=8B头+24B），写 40 字节
                                                   越过可用区 16 字节，砸烂 b 的 chunk 头 */
    printf("C: 越界写完成（40 字节 'A'，越过 a 的可用区 16 字节）\n");
    printf("D: b 前 8 字节 = %.8s（数据区可能还活着）\n", b);
    free(a);
    printf("E: free(a) 成功——灾难引信已埋下\n");
    free(b);                                /* ← 崩溃点：b 的 chunk 头已坏 */
    printf("永远不会执行\n");
    return 0;
}
