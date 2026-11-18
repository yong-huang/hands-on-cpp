#include <stdio.h>       /* printf */
#include <signal.h>     /* signal/SIGUSR1 */
#include <unistd.h>     /* pause */
#include <string.h>     /* strlen —— async-signal-safe 反例的主角 */

static void bad_handler(int sig) {
    /* handler 里做 async-signal-unsafe 的事：printf/malloc 都在黑名单 */
    printf("handler: 收到信号 %d，准备写日志……\n", sig);   /* printf 非安全 */
    char *p = NULL;
    printf("handler: 再解引用 NULL（二次崩溃）\n");
    *p = 1;                         /* ← 崩溃：handler 内 SIGSEGV，bt 有两层 signal 帧 */
}

int main() {
    setvbuf(stdout, NULL, _IONBF, 0);
    signal(SIGUSR1, bad_handler);   /* 注册非 async-signal-safe 的 handler */
    printf("main: 已注册 handler，等待 SIGUSR1（kill -USR1 %d）\n", getpid());
    pause();                        /* 挂起等信号 */
    printf("永远不会执行\n");
    return 0;
}
