// 账务核心 · 批量转账（悬案 12）
// 业务：两个过账 worker 并发搬运资金；watchdog 3 秒内批次未完成即冻结现场。
// 程序无参数，直接运行。
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static pthread_mutex_t mtx_a = PTHREAD_MUTEX_INITIALIZER;  // 账本 A（账户 2001/2002）
static pthread_mutex_t mtx_b = PTHREAD_MUTEX_INITIALIZER;  // 账本 B（账户 3001/3002）
static volatile int batch_done = 0;

static void debit_credit(const char* tag, long from, long to, long cents) {
    printf("[worker %s] 过账 %ld → %ld：%ld 分\n", tag, from, to, cents);
}

// worker A：先记账本 A 再记账本 B
static void* worker_transfer_a(void* arg) {
    (void)arg;
    printf("[worker A] 领取任务：2001 → 3001\n");
    pthread_mutex_lock(&mtx_a);
    printf("[worker A] 持有账本 A，申请账本 B\n");
    usleep(150 * 1000);
    pthread_mutex_lock(&mtx_b);
    debit_credit("A", 2001, 3001, 800);
    pthread_mutex_unlock(&mtx_b);
    pthread_mutex_unlock(&mtx_a);
    return NULL;
}

// worker B：先记账本 B 再记账本 A
static void* worker_transfer_b(void* arg) {
    (void)arg;
    printf("[worker B] 领取任务：3002 → 2002\n");
    pthread_mutex_lock(&mtx_b);
    printf("[worker B] 持有账本 B，申请账本 A\n");
    usleep(150 * 1000);
    pthread_mutex_lock(&mtx_a);
    debit_credit("B", 3002, 2002, 500);
    pthread_mutex_unlock(&mtx_a);
    pthread_mutex_unlock(&mtx_b);
    return NULL;
}

// watchdog：3 秒内批次没完成就冻结现场（abort 拍照）
static void* watchdog(void* arg) {
    (void)arg;
    for (int tick = 0; tick < 30; ++tick) {
        if (batch_done) {
            return NULL;
        }
        usleep(100 * 1000);
    }
    fprintf(stderr, "[watchdog] LEDGER-2412 批量转账 3s 未完成，冻结现场\n");
    abort();
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("[ledger] 批量转账批次启动\n");
    pthread_t ta, tb, tw;
    pthread_create(&ta, NULL, worker_transfer_a, NULL);
    pthread_create(&tb, NULL, worker_transfer_b, NULL);
    pthread_create(&tw, NULL, watchdog, NULL);
    pthread_join(ta, NULL);
    pthread_join(tb, NULL);
    pthread_join(tw, NULL);
    printf("[ledger] 批次完成\n");
    return 0;
}
