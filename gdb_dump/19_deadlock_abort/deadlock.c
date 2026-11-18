#define _GNU_SOURCE
#include <stdio.h>       /* printf */
#include <pthread.h>    /* pthread_mutex */
#include <unistd.h>     /* sleep */
#include <stdlib.h>      /* abort */
#include <string.h>     /* memset */

/* AB-BA 死锁 + watchdog 5 秒超时 abort：
   T1: lock(A) → sleep → lock(B)
   T2: lock(B) → sleep → lock(A)
   两线程互相等 → watchdog 到点 abort 拍 core */
static pthread_mutex_t A = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t B = PTHREAD_MUTEX_INITIALIZER;

static void *t1_body(void *) {
    pthread_mutex_lock(&A);
    printf("T1: 持有 A，去拿 B\n");
    sleep(1);
    pthread_mutex_lock(&B);             /* ← T1 卡在这：等 T2 放 B */
    printf("T1: 两个锁都拿到了\n");
    return NULL;
}

static void *t2_body(void *) {
    pthread_mutex_lock(&B);
    printf("T2: 持有 B，去拿 A\n");
    sleep(1);
    pthread_mutex_lock(&A);             /* ← T2 卡在这：等 T1 放 A */
    printf("T2: 两个锁都拿到了\n");
    return NULL;
}

int main() {
    setvbuf(stdout, NULL, _IONBF, 0);
    pthread_t a, b;
    pthread_create(&a, NULL, t1_body, NULL);
    pthread_create(&b, NULL, t2_body, NULL);
    sleep(5);                           /* watchdog：5 秒内没跑完就认定死锁 */
    printf("watchdog: 超时——判定死锁，abort 拍 core\n");
    abort();                            /* ← 拍照点：SIGABRT core */
}
