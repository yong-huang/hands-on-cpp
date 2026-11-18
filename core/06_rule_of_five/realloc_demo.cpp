// realloc_demo.cpp —— 本实验的主角：同一段 push_back 代码，noexcept 有/无两版的计数对比
// vector 扩容搬运元素时走 move_if_noexcept：移动构造带 noexcept 才用移动，否则退回拷贝。
#include <cstdio>
#include <vector>

#include "my_string_v2.h"

int main() {
    std::printf("-- 版本 A：MyString（移动带 noexcept）--\n");
    {
        using S = BasicString<true>;
        S::reset();
        std::vector<S> v;
        for (int i = 0; i < 8; ++i) {
            v.push_back(S("elem"));   // 每次 push：临时对象 → 移动构造
        }
        S::report("A");
        const size_t realloc_moves = S::move_ctor_ - 8;   // 扣除 8 次 push 自身的移动
        std::printf("  扩容搬运走移动：%zu 次移动 = 8 次 push + %zu 次扩容搬运，0 次拷贝\n",
                    S::move_ctor_, realloc_moves);
        if (S::copy_ctor_ != 0) {
            std::fprintf(stderr, "断言失败：noexcept 版扩容不应产生拷贝\n");
            return 1;
        }
    }

    std::printf("-- 版本 B：FragileString（同代码，移动不带 noexcept）--\n");
    {
        using S = BasicString<false>;
        S::reset();
        std::vector<S> v;
        for (int i = 0; i < 8; ++i) {
            v.push_back(S("elem"));   // push 仍走移动；扩容搬运则退化为拷贝
        }
        S::report("B");
        std::printf("  扩容搬运退化：%zu 次移动恰为 8 次 push；扩容搬运改用 %zu 次拷贝\n",
                    S::move_ctor_, S::copy_ctor_);
        if (S::move_ctor_ != 8 || S::copy_ctor_ == 0) {
            std::fprintf(stderr, "断言失败：无 noexcept 版扩容应恰好 8 次移动 + 若干拷贝\n");
            return 1;
        }
    }

    std::printf("结论：唯一差别是移动构造的 noexcept 标注，扩容行为完全不同。\n");
    return 0;
}
