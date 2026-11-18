#include <cstdio>      /* printf */
#include <cstring>     /* memset */

/* setvbuf 无缓冲：崩前自述落袋（项目 4 教训） */
struct Worker {
    long id;
    virtual long salary() { return 100; }       /* vptr 在对象头：多态的代价 */
    virtual ~Worker() = default;
};

struct Boss : Worker {
    long bonus;
    long salary() override { return 9000; }
};

int main() {
    setvbuf(stdout, NULL, _IONBF, 0);
    Boss b; b.id = 1; b.bonus = 50;
    Worker *w = &b;                              /* 多态指针：靠 vptr 找 salary */
    printf("A: w->salary()=%ld（正常调用）\n", w->salary());

    /* 伪造 vtable：一块静态内存，表项全是"对齐的签名值"0x5a5a…58。
       直接把对象头 memset 成签名会让查表崩在读表那一步（pc 停在 main）；
       让 vptr 指向可读的假表、表项是对齐垃圾，pc 才会真正跳进垃圾地址 */
    static long fake_vtable[4];
    for (auto &entry : fake_vtable) entry = 0x5a5a5a5a5a5a5a58L;
    *(void **)w = fake_vtable;                   /* ← 案发行：vptr 指向伪造 vtable */
    printf("B: vptr 已指向伪造 vtable（表项全是 0x5a5a…58）\n");

    w->salary();                                 /* ← 崩溃：查表取出签名指针后跳进去 */
    printf("永远不会执行\n");
    return 0;
}
