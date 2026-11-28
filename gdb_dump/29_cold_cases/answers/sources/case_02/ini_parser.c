/* =============================================================================
 * ini_parser.c —— 配置中心下发配置的 INI 解析器
 *
 * 业务行为：
 *   1. 解析配置中心下发的 INI 文本。节头两种写法：
 *        [name]    普通节；
 *        [[name]]  嵌套节（节名本身又是一层节头，可多层套用）；
 *   2. 解析采用递归下降：parse_section 每识别一个节头就带着输入游标与
 *      嵌套深度向下一层下降，直到游标处不再出现新的节头为止；
 *   3. 每个节收集若干 key=value 行，节名与键值提交给配置仓库计数落账。
 * ============================================================================= */
#include <stdio.h>
#include <string.h>

/* 配置中心本轮下发的文本：新版本允许 [[嵌套节]] 写法 */
static const char *kDownlink =
    "[meta]\n"
    "region=cn-north-7\n"
    "[[rack7]]\n"
    "shelf=A3\n"
    "units=42\n";

static int g_sections;   /* 配置仓库：已解析节计数 */
static int g_keys;       /* 配置仓库：已解析键计数 */

/* 递归下降解析一个节；返回本节收集到的键数量。
 * cur   —— 输入游标，每层推进后回写；
 * depth —— 当前嵌套深度，随 [[ 层数递增，帧间以此相辨。 */
static int parse_section(const char **cur, int depth) {
    const char *p = *cur;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
        p++;                               /* 跳过空白与换行 */
    if (*p != '[') {                       /* 基例：不再有节头，本层结束 */
        *cur = p;
        return 0;
    }
    int keys = 0;
    if (p[1] == '[') {                     /* 嵌套节 [[name]]：内层节头紧贴外层
                                            * 同一游标直接向内层下降 */
        keys += parse_section(cur, depth + 1);
        p = *cur;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
            p++;
    } else {
        p++;                               /* 吃掉 '[' */
        const char *name = p;
        while (*p && *p != ']' && *p != '[')
            p++;
        int nlen = (int)(p - name);
        if (*p == ']')
            p++;
        *cur = p;
        g_sections++;
        printf("section depth=%d name=%.*s\n", depth, nlen, name);
    }
    p = *cur;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
        p++;                               /* 节体从首个有效字符开始 */
    while (*p && *p != '[') {              /* 节体：key=value 行 */
        const char *key = p;
        while (*p && *p != '=' && *p != '\n')
            p++;
        int klen = (int)(p - key);
        if (*p == '=') {
            const char *val = ++p;
            while (*p && *p != '\n')
                p++;
            printf("  key depth=%d %.*s=%.*s\n", depth, klen, key,
                   (int)(p - val), val);
            g_keys++;
            keys++;
        }
        p = *p ? p + 1 : p;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
            p++;
        *cur = p;
    }
    if (*p == '[')                         /* 节体后紧跟下一节头：向下一层 */
        keys += parse_section(cur, depth + 1);
    return keys;
}

/* 解析入口：整份下发布局从深度 0 开始下降 */
static int ini_load(const char *text) {
    const char *cur = text;
    return parse_section(&cur, 0);
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);      /* 无缓冲：自述在崩溃前全部落袋 */

    printf("config center downlink: %zu bytes, nested dialect enabled\n",
           strlen(kDownlink));
    int keys = ini_load(kDownlink);
    printf("config store: sections=%d keys=%d\n", g_sections, g_keys);
    return keys >= 0 ? 0 : 1;
}
