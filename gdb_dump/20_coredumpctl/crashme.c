#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* 崩给 systemd-coredump：SIGSEGV 后转储被 journald 收编，coredumpctl 管家查询 */
int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("crashme: pid=%d 即将在 3 秒后崩出（core_pattern=|systemd-coredump）\n", getpid());
    sleep(3);
    char *p = NULL;
    printf("crashme: 解引用 NULL\n");
    *p = 1;                             /* ← SIGSEGV：systemd-coredump 接管转储 */
    printf("永远不会执行\n");
    return 0;
}
