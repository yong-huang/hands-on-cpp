#include <stdio.h>          /* printf */

/* 案 A · 金丝雀：off-by-one 越界写坏邻居变量 guard，
   越界写本身不崩——崩在检测点；core 里的脏值指认真凶 */
void process(int n) {
    int arr[4] = {0, 0, 0, 0};
    int guard = 0x11111111;             /* 金丝雀：邻居变量，值专用 */
    for (int i = 0; i <= n; i++)        /* ← 案发行：i==4 时 arr[4] 越界 */
        arr[i] = i * 10;
    printf("process: guard=%x（期望 11111111）\n", guard);
    if (guard != 0x11111111) {
        *(int *)0 = 1;                  /* ← 崩溃点：金丝雀死了，主动定格现场 */
    }
}

int main(void) {
    process(4);
    return 0;
}
