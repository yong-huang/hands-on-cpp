#include <pthread.h>        /* 线程：为了在 core 里凑出两条线程的快照 */
#include <stdio.h>
#include <unistd.h>

static void *worker(void *arg) {
    (void)arg;
    sleep(1);               /* 让主线程先停在 pthread_join 里等 */
    int *p = NULL;
    printf("worker: 踩雷前\n");
    *p = 1;                 /* SIGSEGV：一个线程死，全进程跟着死 */
    return NULL;
}

int main(void) {
    pthread_t t;
    pthread_create(&t, NULL, worker, NULL);
    pthread_join(t, NULL);  /* 主线程停在这里 —— core 里能看到它等在哪个系统调用 */
    printf("永远不会执行\n");
    return 0;
}
