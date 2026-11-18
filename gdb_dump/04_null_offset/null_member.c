#include <stddef.h>         /* offsetof */
#include <stdio.h>
#include <stdlib.h>         /* NULL / atoi */

/* 玩家结构体：成员偏移是本案的关键物证 */
struct player {
    int hp;                 /* +0  */
    int mp;                 /* +4  */
    char name[8];           /* +8  */
    int score;              /* +16 */
};

int main(int argc, char **argv) {
    /* 无缓冲 stdout：崩溃瞬间未刷新的 stdio 缓冲会随进程一起丢——
       不加这行，offsetof 表在管道模式下永远看不到（printf 调试经典坑） */
    setvbuf(stdout, NULL, _IONBF, 0);
    struct player *p = NULL;                    /* 基址是 NULL，成员全在天上 */
    int off = (argc > 1) ? atoi(argv[1]) : 16;  /* 要踩的成员偏移：4 或 16 */
    printf("null_member: offsetof hp=%zu mp=%zu name=%zu score=%zu\n",
           offsetof(struct player, hp), offsetof(struct player, mp),
           offsetof(struct player, name), offsetof(struct player, score));
    printf("null_member: 即将访问基址 NULL + 偏移 %d\n", off);
    if (off == 4) {
        p->mp = 1;          /* ← 崩溃：写地址 0x4，si_addr 将是 0x4 */
    } else {
        p->score = 100;     /* ← 崩溃：写地址 0x10，si_addr 将是 0x10 */
    }
    return 0;
}
