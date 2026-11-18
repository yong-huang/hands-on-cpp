#include <cstdio>      /* printf */

/* 析构后调用：对象内存已还给堆，vptr 槽位的值不可信 */
struct Session {
    long uid;
    virtual long cost() { return 1; }
    virtual ~Session() = default;
};

int main() {
    setvbuf(stdout, NULL, _IONBF, 0);
    Session *s1 = new Session(); s1->uid = 7;
    Session *s2 = new Session(); s2->uid = 8;
    printf("A: s1/s2 cost=%ld/%ld（析构前正常）\n", s1->cost(), s2->cost());
    delete s1;                                   /* tcache 链：[s1] */
    delete s2;                                   /* tcache 链：[s2 → s1]，s2 的 vptr 槽位被 next 覆盖 */
    printf("B: 两次 delete 完成（s2 的 vptr 槽位 = tcache next，safe-linking 异或后的值）\n");
    printf("C: cost=%ld\n", s2->cost());        /* ← 崩溃：查表读出垃圾函数指针后跳进去 */
    printf("永远不会执行\n");
    return 0;
}
