// closure.cpp —— lambda 与手写等价闭包类：同一输入同输出，计数同步
// lambda 的本质：编译器生成的匿名类类型，捕获的变量是它的成员，调用走 operator()。
#include <cstdio>

int main() {
    int base = 100;
    int bump = 5;

    // 值捕获版 lambda：base/bump 被拷贝进闭包对象
    auto by_val = [base, bump](int x) { return x + base + bump; };

    // 手写等价闭包类：编译器为上面的 lambda 生成的代码与此等价
    struct ByValClosure {
        int base;   // 捕获的变量就是成员
        int bump;
        int operator()(int x) const { return x + base + bump; }  // 调用即 operator()
    };
    ByValClosure by_val_class{base, bump};

    const bool same1 = by_val(1) == by_val_class(1) && by_val(7) == by_val_class(7);
    std::printf("值捕获：lambda(1)=%d 闭包类(1)=%d；lambda(7)=%d 闭包类(7)=%d\n",
                by_val(1), by_val_class(1), by_val(7), by_val_class(7));

    // mutable 版：修改"自己的拷贝"——闭包成员可变，外部 base 不动
    auto mut = [base]() mutable { ++base; return base; };
    struct MutClosure {
        int base;
        int operator()() { return ++base; }   // 非 const operator()：成员可改
    };
    MutClosure mut_class{base};

    const int l1 = mut(), l2 = mut();
    const int c1 = mut_class(), c2 = mut_class();
    std::printf("mutable：lambda 两次=%d,%d（自己的拷贝 101→102）；闭包类两次=%d,%d\n",
                l1, l2, c1, c2);
    std::printf("外部 base 仍是 %d（值捕获改的是副本）\n", base);

    const bool same2 = (l1 == 101 && l2 == 102) && (c1 == 101 && c2 == 102) && base == 100;
    if (!same1 || !same2) {
        std::fprintf(stderr, "断言失败：lambda 与手写闭包类行为不一致\n");
        return 1;
    }

    // 引用捕获对照：改的是外部本体
    auto by_ref = [&base]() { base += 10; return base; };
    by_ref();
    std::printf("引用捕获：by_ref() 后外部 base=%d（改的就是本体）\n", base);
    if (base != 110) { std::fprintf(stderr, "断言失败：引用捕获应改外部本体\n"); return 1; }

    std::printf("断言通过：lambda = 编译器生成的闭包类（捕获即成员，调用即 operator()）\n");
    return 0;
}
