// named_rref.cpp —— 证明"具名右值引用是左值"：decltype(表达式) 与 decltype((变量)) 的分野
#include <cstdio>
#include <type_traits>
#include <utility>

void g(int&)       { std::printf("g(int&)——绑定到了左值\n"); }
void g(int&&)      { std::printf("g(int&&)——绑定到了右值\n"); }

int main() {
    int&& rr = 42;                              // rr 是右值引用，但 rr 这个变量名是左值

    // decltype(变量名) 给出声明类型 int&&；decltype((表达式)) 给出值类别视角 int&
    static_assert(std::is_same_v<decltype(rr), int&&>,  "decltype(rr)：声明类型 int&&");
    static_assert(std::is_same_v<decltype((rr)), int&>, "decltype((rr))：表达式是左值 → int&");

    g(rr);              // 走 int&：具名即左值
    g(std::move(rr));   // 走 int&&：move 归还右值身份
    std::printf("结论：右值引用是'声明为右值引用的左值变量'\n");

    rr = 100;           // 且它真实可写——42 所在的临时被它延长了生命周期
    std::printf("rr = %d（临时对象的生命周期被引用延长）\n", rr);
    return 0;
}
