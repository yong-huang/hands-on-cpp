#include <cstdio>      /* printf */
#include <stdexcept>   /* runtime_error */
#include <string>      /* string */
#include <cstdio>     /* snprintf 在cstdio也有，双保险 */

/* setvbuf 无缓冲：abort 前把 std::terminate 的输出落袋 */
static void withdraw(int balance, int amount) {
    if (amount > balance) {
        char msg[80];       /* 动态拼接：消息含业务数值，编译期不存在于 .rodata */
        snprintf(msg, sizeof msg, "insufficient funds: balance=%d, amount=%d",
                 balance, amount);
        throw std::runtime_error(msg);   /* ← 抛出点：异常从这里起飞 */
    }
    printf("withdraw ok: %d\n", amount);
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("main: 开始转账（将抛出未捕获异常）\n");
    withdraw(100, 250);         /* ← 抛出点：异常从这里起飞 */
    printf("永远不会执行\n");
    return 0;
}
