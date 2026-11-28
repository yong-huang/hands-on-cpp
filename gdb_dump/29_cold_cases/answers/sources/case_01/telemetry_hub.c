/* =============================================================================
 * telemetry_hub.c —— 传感器网关遥测汇聚服务
 *
 * 业务行为：
 *   1. 网关上电加载本站点采样设备注册表（设备编号 / 最近批次序号 /
 *      量程折算系数 / 在线通道数）。批次序号是续拉游标：每台设备的下一批
 *      采样从"最近批次序号 + 1"开始拉取；
 *   2. 上位机按调度单逐台下发拉批指令（设备编号 + 采样配额）；
 *   3. 网关按编号在注册表内查设备：查到则从续拉游标处取配额内采样点，
 *      逐点乘量程系数折算工程量，批末把游标推进到本批最后一个序号。
 *      未登记的编号返回 NULL，由调用方按调度单兜底处理。
 * ============================================================================= */
#include <stdio.h>
#include <string.h>
#include <stddef.h>

/* 设备注册表条目：编号是主键，序号是续拉游标 */
typedef struct device {
    char   id[8];        /* +0  设备编号 */
    long   last_seq;     /* +8  最近批次序号 */
    double scale;        /* +16 量程折算系数 */
    int    channels;     /* +24 在线通道数 */
} device_t;

#define REGISTRY_ROWS 3

static device_t g_registry[REGISTRY_ROWS] = {
    { "GW-0001", 4021, 0.25, 8 },
    { "GW-0002", 5177, 0.50, 12 },
    { "GW-0003", 6108, 1.00, 4 },
};

/* 本轮调度单：GW-0009 来自工单，是新上架待入库的设备 */
static const char *g_schedule[] = { "GW-0002", "GW-0009", "GW-0001" };
#define SCHEDULE_ROWS 3

/* 按编号在注册表内查设备；未登记的编号返回 NULL */
static device_t *registry_find(const char *id) {
    for (int i = 0; i < REGISTRY_ROWS; i++)
        if (strcmp(g_registry[i].id, id) == 0)
            return &g_registry[i];
    return NULL;
}

/* 为一台设备拉一个采样批：折算工程量，推进游标，返回本批合计 */
static double read_batch(device_t *dev, int quota) {
    long seq = dev->last_seq;              /* 从续拉游标处起批 */
    double total = 0.0;
    for (int k = 1; k <= quota; k++)
        total += (double)(seq + k) * dev->scale;
    dev->last_seq = seq + quota;           /* 游标推进到批尾 */
    printf("  %.*s batch seq %ld..%ld channels=%d total=%.3f\n",
           (int)sizeof dev->id, dev->id, seq, seq + quota,
           dev->channels, total);
    return total;
}

/* 汇聚一轮调度单：逐台拉批，汇总全网关工程量 */
static double gather_round(void) {
    double hub_total = 0.0;
    for (int s = 0; s < SCHEDULE_ROWS; s++) {
        const char *focus = g_schedule[s];
        device_t *dev = registry_find(focus);
        printf("dispatch %s -> device %p\n", focus, (void *)dev);
        hub_total += read_batch(dev, 64);
    }
    return hub_total;
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);      /* 无缓冲：自述在崩溃前全部落袋 */

    printf("telemetry hub up: registry rows=%d schedule rows=%d\n",
           REGISTRY_ROWS, SCHEDULE_ROWS);
    for (int i = 0; i < REGISTRY_ROWS; i++)
        printf("  registry[%d] %.*s last_seq=%ld scale=%.2f channels=%d\n",
               i, (int)sizeof g_registry[i].id, g_registry[i].id,
               g_registry[i].last_seq, g_registry[i].scale,
               g_registry[i].channels);

    double hub_total = gather_round();
    printf("hub: all batches total=%.3f\n", hub_total);
    return 0;
}
