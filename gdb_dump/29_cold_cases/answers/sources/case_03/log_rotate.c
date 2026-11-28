/* =============================================================================
 * log_rotate.c —— 网关日志轮转归档
 *
 * 业务行为：
 *   1. 服务把当前日志段按大小切分：单段超过 SEGMENT_LIMIT 就触发归档，
 *      为归档件拼出段路径（归档目录 + 段序号 + 压缩后缀），格式
 *      /log/telemetry/archive-%06ld.gz；
 *   2. 归档前先盘点目录里的旧段：逐段核对段序号与段大小，算出本轮
 *      归档配额（配额 = 保留上限 − 已占用）；
 *   3. 段路径拼好后，向归档清单上报一行"段路径 + 段大小"；清单行需要
 *      一块临时缓冲，从堆上现取现还；
 *   4. 上报完成后本轮轮转收尾，进入下一段的切分。
 * ============================================================================= */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PATH_CAP       24                 /* 段路径缓冲容量 */
#define STAMP_CAP      16                 /* 段序号缓冲容量 */
#define NOTE_CAP       64                 /* 清单行缓冲容量 */
#define SEGMENT_LIMIT  (128L * 1024 * 1024)   /* 单段大小上限（字节） */

static const char *g_log_dir = "/log/telemetry";   /* 归档目录 */
static const char *g_suffix = ".gz";               /* 归档压缩后缀 */

/* 归档目录里的旧段台账：段序号 → 段大小 */
static const long g_prev_segments[][2] = {
    { 123450, 134152192 },
    { 123451, 134201344 },
    { 123452, 134193152 },
};
#define PREV_ROWS (sizeof g_prev_segments / sizeof g_prev_segments[0])

/* 盘点旧段：逐段核对，返回已占用字节数 */
static long archive_audit(void) {
    long used = 0;
    printf("audit: %zu previous segments in %s\n", PREV_ROWS, g_log_dir);
    for (size_t i = 0; i < PREV_ROWS; i++) {
        printf("  audit: archive-%06ld%s %ld bytes\n",
               g_prev_segments[i][0], g_suffix, g_prev_segments[i][1]);
        used += g_prev_segments[i][1];
    }
    return used;
}

/* 归档清单上报：一行"段路径 + 段大小"写入清单缓冲后落账 */
static void report_manifest(const char *path, long bytes) {
    char *line = malloc(NOTE_CAP);        /* 清单行临时缓冲 */
    snprintf(line, NOTE_CAP, "manifest: %s %ld bytes", path, bytes);
    printf("%s\n", line);
    free(line);
}

/* 段切分 staging：拼出本段归档路径，随后触发清单上报 */
static void rotate_stage(long seq, long bytes) {
    char *path = malloc(PATH_CAP);        /* 段路径缓冲 */
    char stamp[STAMP_CAP];
    snprintf(stamp, sizeof stamp, "%06ld", seq);
    strcpy(path, g_log_dir);
    strcat(path, "/archive-");
    strcat(path, stamp);                  /* 段序号接在目录前缀之后 */
    strcat(path, g_suffix);
    printf("stage: %s (%ld bytes)\n", path, bytes);
    report_manifest(path, bytes);         /* 清单上报：临时缓冲从这里取 */
    free(path);                           /* 段路径缓冲交还堆管理器 */
}

/* 本轮轮转入口：先盘点旧段，超过单段上限的才切分归档 */
static void rotate_round(long seq, long bytes) {
    printf("rotate: dir=%s suffix=%s\n", g_log_dir, g_suffix);
    long used = archive_audit();
    printf("rotate: retention pool used %ld bytes\n", used);
    if (bytes <= SEGMENT_LIMIT) {
        printf("rotate: segment %06ld still under limit, skip staging\n", seq);
        return;
    }
    printf("rotate: segment %06ld full (%ld bytes), staging archive\n", seq, bytes);
    rotate_stage(seq, bytes);
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);      /* 无缓冲：自述在崩溃前全部落袋 */

    printf("log rotate: round begin, policy limit %ld bytes/segment\n",
           SEGMENT_LIMIT);
    rotate_round(123456, SEGMENT_LIMIT + 4096);   /* 段满：超上限 4KB 触发归档 */
    printf("log rotate: round done, next segment starts\n");
    return 0;
}
