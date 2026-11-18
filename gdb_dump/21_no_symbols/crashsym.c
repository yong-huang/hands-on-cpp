#include <stdio.h>
#include <string.h>

/* 供无符号断案：strip 后只剩地址，符号文件（分离版）是唯一钥匙 */
static int secret_calc(int x) {
    return x * 7 + 3;                       /* 内部函数：符号剥离后无名字 */
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    char buf[8] = "ok";
    int n = (argc > 1) ? atoi(argv[1]) : 0;
    printf("n=%d secret=%d buf=%s\n", n, secret_calc(n), buf);
    if (n > 0) {
        char *p = NULL;
        printf("踩雷前\n");
        *p = n;                             /* ← 崩溃点：NULL 解引用 */
    }
    return 0;
}
