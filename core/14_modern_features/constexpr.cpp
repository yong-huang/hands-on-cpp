// constexpr.cpp —— 编译期 fib：结果用作数组大小与模板实参（非 constexpr 则编译失败）
#include <cstdio>

constexpr long long fib(int n) {          // C++14 起允许循环/局部变量
    long long a = 0, b = 1;
    for (int i = 0; i < n; ++i) {
        long long next = a + b;
        a = b;
        b = next;
    }
    return a;
}

static_assert(fib(20) == 6765, "fib(20) 在编译期就算完了");

constexpr int table_size = fib(10) + 1;   // 编译期值 → 数组大小
int table[table_size];                    // fib(10)=55 → 56 个元素

template <int N>
struct Tagged {};
Tagged<fib(12)> tagged;                   // 编译期值 → 模板实参

int main() {
    constexpr auto at_runtime_check = fib(25);   // 仍是编译期
    static_assert(at_runtime_check == 75025);
    std::printf("fib(20)=%lld（编译期）fib(10)=%lld 数组大小=%d\n",
                fib(20), fib(10), table_size);
    std::printf("数组与模板实参都用了编译期结果——把 fib 改成非 constexpr 会直接编译失败\n");

    // 对照：运行期也能用同一个函数（constexpr 双面性）
    int n = 0;
    std::scanf("%d", &n);
    if (n < 0 || n > 90) { std::printf("跳过运行期演示\n"); return 0; }
    std::printf("运行期 fib(%d)=%lld（同一函数两栖）\n", n, fib(n));
    return 0;
}
