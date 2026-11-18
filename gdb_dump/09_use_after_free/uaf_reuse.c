#include <stdio.h>      /* printf */
#include <stdlib.h>     /* malloc/free */
#include <string.h>     /* strcpy/memset */

/* setvbuf 无缓冲：崩溃瞬间未刷新的 stdio 缓冲会丢（项目 4 的教训） */
static void real_logout(void) { printf("logout called\n"); }

struct session {
    char user[16];
    long uid;
    void (*logout)(void);   /* 偏移 24：本案的受害槽位 */
};

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    struct session *s = malloc(sizeof *s);
    strcpy(s->user, "alice");
    s->uid = 1001;
    s->logout = real_logout;
    printf("A 分配并初始化: user=%s uid=%ld logout=%p\n", s->user, s->uid, (void *)s->logout);

    free(s);                /* ← tcache 入库：前 16 字节被 next/key 元数据覆盖 */
    printf("B free 后前8字节: 0x%016lx（tcache next 元数据，'alice' 已没了）\n",
           *(unsigned long *)s->user);

    struct session *v = malloc(sizeof *s);   /* 同尺寸 LIFO：拿回的就是这块 */
    printf("C 同尺寸再分配: %s（v=%p s=%p）\n",
           v == (void *)s ? "拿回同一块（tcache 复用）" : "拿到别的块", (void *)v, (void *)s);

    long *w = (long *)v;                        /* 新主人把它当 long 数组用 */
    memset(v, 0, sizeof *s);
    w[3] = 0x5a5a5a5a5a5a5a58L;                 /* 覆写 logout 槽位（偏移 24）
                                                   注意尾字节 0x58：arm64 取指要求 4 字节
                                                   对齐，0x…5a 这种偶数尾巴会直接 SIGBUS */
    printf("D 新主人覆写后 s->logout = %p（签名值）\n", (void *)s->logout);

    s->logout();            /* ← UAF 崩溃：跳进 0x5a5a… 未映射地址 */
    printf("永远不会执行\n");
    return 0;
}
