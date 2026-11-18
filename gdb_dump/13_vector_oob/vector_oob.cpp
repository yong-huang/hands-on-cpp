#include <cstdio>       /* printf */
#include <vector>       /* vector */

/* 同一份越界代码：-O2 release 版 operator[] 无检查 → 真实 SIGSEGV；
   -D_GLIBCXX_ASSERTIONS 版 → 断言当场拦截（__glibcxx_assert）。
   argv[1]=='a' 走 release 才有的路：v[i] 越界读并把结果累加（防优化删除） */
int main(int argc, char **argv) {
    std::vector<int> v = {10, 20, 30};
    long sum = 0;
    for (int i = 0; i < 1000000; i++) {         // 越界很远，踩进未映射区
        sum += v[i];                            /* ← 案发行：operator[] 无边界检查 */
    }
    printf("sum=%ld（release 版多半崩在半路，assert 版走不到这）\n", sum);
    return 0;
}
