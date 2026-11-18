// const_violations.cpp —— 五处真实违规，由宏选择；这是"放开注释逐个编译记录"的自动化版
// 脚本用 clang++ -DVIOLATION_N 逐个编译，每一处必须编译失败，报错原文落盘 logs/。
// 不带宏编译则全部违规被 #ifdef 挡住，程序正常编译运行——证明违规点全在注释/宏的控制之下。
#include <cstdio>

int main() {
    int x = 1;
    int y = 2;
    (void)y;                     // 仅被 VIOLATION_2 使用
    const int cx = 10;
    const int* cpi = &cx;        // 所指之物只读
    int* const cpc = &x;         // 指针本身只读
    const int& crc = x;          // x 的只读别名

#ifdef VIOLATION_1
    *cpi = 5;                    // ❌ assignment of read-only location '*cpi'（低层 const）
#endif
#ifdef VIOLATION_2
    cpc = &y;                    // ❌ cannot assign to variable 'cpc' with const-qualified type（顶层 const）
#endif
#ifdef VIOLATION_3
    crc = 9;                     // ❌ assignment of read-only reference 'crc'（const 引用）
#endif
#ifdef VIOLATION_4
    int* p2 = &cx;               // ❌ const int* 不能初始化 int*：等于私开一扇写窗口
    std::printf("%d", *p2);
#endif
#ifdef VIOLATION_5
    int t = 0;
    constexpr int n = t;         // ❌ constexpr 变量必须由常量表达式初始化，t 是运行期变量
    std::printf("%d", n);
#endif

    // 对照组：合法写法
    *cpc = 5;                    // ✅ 顶层 const 不限制所指之物
    x = *cpc + crc;              // ✅ 通过 const 指针/引用读
    std::printf("x=%d *cpi=%d\n", x, *cpi);
    return 0;
}
