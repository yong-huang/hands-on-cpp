#include <stdio.h>

static void recurse(int n) {
    char buf[256];          /* 每帧多吃 256 字节，让栈更快见底 */
    buf[0] = (char)n;
    recurse(n + 1);         /* ← 崩溃：无条件递归耗尽栈，SIGSEGV */
}

int main(void) {
    recurse(0);
    return 0;
}
