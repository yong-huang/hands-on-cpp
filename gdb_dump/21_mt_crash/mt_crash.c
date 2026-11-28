#include <stdio.h>       /* printf */
#include <pthread.h>    /* pthread_* */
#include <unistd.h>     /* sleep */

/* setvbuf 无缓冲：崩前自述落袋 */
static void *worker(void *arg) {
    long id = (long)arg;
    for (int i = 0; i < 8; i++) {
        printf("worker%ld: working %d\n", id, i);
        usleep(300 * 1000);
        if (id == 2 && i == 1) {         /* 2 号 worker 第 2 轮就崩：
                                            此时 worker1/3 还在 usleep 里——
                                            core 快照才收得到全部 4 线程 */
            int *p = NULL;
            printf("worker2: 踩雷前（解引用 NULL）\n");
            *p = 1;                      /* ← 崩溃：SIGSEGV 在这个线程 */
        }
    }
    printf("worker%ld: done\n", id);
    return (void *)id;
}

int main() {
    setvbuf(stdout, NULL, _IONBF, 0);
    pthread_t tid[3];
    for (long i = 1; i <= 3; i++)
        pthread_create(&tid[i - 1], NULL, worker, (void *)i);
    for (int i = 0; i < 3; i++)
        pthread_join(tid[i], NULL);      /* ← 主线程停在 join：core 里能看到它等在哪 */
    printf("main: all joined\n");
    return 0;
}
