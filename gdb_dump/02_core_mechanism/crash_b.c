#include <stdio.h>          /* printf */

int main(void) {
    /* volatile：阻止编译器把 0 当常量折叠掉，让除法发生在运行期 */
    volatile int z = 0;
    volatile int x = 42;
    /* arm64 的整数除零不触发信号：硬件直接返回 0，程序继续跑（x86 才会 SIGFPE） */
    printf("crash_b: x/z = %d（arm64 整数除零不崩，硬件返回 0）\n", x / z);
    printf("crash_b: __builtin_trap 自爆（arm64 编译成 brk -> SIGTRAP）\n");
    __builtin_trap();       /* 同一源码两种架构：arm64 的 brk -> SIGTRAP(5)，x86 的 ud2 -> SIGILL(4) */
    printf("永远不会执行\n");
    return 0;
}
