/* =============================================================================
 * log_rotate.c —— 网关日志轮转归档
 *
 * 业务行为：
 *   1. 服务把当前日志段按大小切分：段满后为归档件拼出段路径
 *      （归档目录 + 段序号 + 压缩后缀），段路径格式
 *      /log/telemetry/archive-%06ld.gz；
 *   2. 段路径拼好后，向归档清单上报一行"段路径 + 段大小"；清单行需要
 *      一块临时缓冲，从堆上现取现还；
 *   3. 上报完成后，本轮轮转收尾，进入下一段的切分。
 * ============================================================================= */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PATH_CAP   24        /* 段路径缓冲容量 */
#define STAMP_CAP  16        /* 段序号缓冲容量 */
#define NOTE_CAP   64        /* 清单行缓冲容量 */

static const char *g_log_dir = "/log/telemetry";   /* 归档目录 */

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
    strcat(path, ".gz");
    printf("stage: %s (%ld bytes)\n", path, bytes);
    report_manifest(path, bytes);         /* 清单上报：临时缓冲从这里取 */
    free(path);                           /* 段路径缓冲交还堆管理器 */
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);      /* 无缓冲：自述在崩溃前全部落袋 */

    printf("log rotate: segment full, staging archive\n");
    printf("log rotate: dir=%s suffix=.gz\n", g_log_dir);
    rotate_stage(123456, 134217728L);
    printf("rotate: staged, next segment starts\n");
    return 0;
}
