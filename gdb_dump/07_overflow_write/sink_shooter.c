#include <stdio.h>          /* printf */

long data[2] = {41, 42};                /* 全局稳定数据，本该绝对安全 */

void sink(long *p) {                    /* #0 崩溃点：它只是路过 */
    printf("sink: 收到 p=%p\n", (void *)p);
    *p = 7;                             /* ← 崩溃在这里：p 已是脏值 */
}

void shooter(void) {                    /* 案发现场：越界写坏 p */
    long arr[4] = {1, 2, 3, 4};
    long *p = data;                     /* 指向全局，本来万无一失 */
    printf("shooter: p=%p\n", (void *)p);
    for (int i = 0; i <= 4; i++)        /* ← 案发行：i==4 时 arr[4] 越界 */
        arr[i] = 0x5a5a5a5a5a5a5a5aL;   /* 脏值签名：写进谁的槽位谁知道 */
    printf("shooter: p=%p（若被改写会现出 5a5a 签名）\n", (void *)p);
    sink(p);                            /* 把（可能已脏的）指针递下去 */
}

int main(void) {
    shooter();
    return 0;
}
