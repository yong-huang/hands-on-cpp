// my_move.h —— 手写 std::move：一行核心实现 + 类型级对照验证
// std::move 不移动任何东西：它只是把表达式标成右值（返回 T&&），真正搬资源的是移动构造。
#pragma once
#include <type_traits>
#include <utility>

template <typename T>
constexpr std::remove_reference_t<T>&& my_move(T&& t) noexcept {
    return static_cast<std::remove_reference_t<T>&&>(t);   // 全部秘密：转成右值引用
}

// —— 编译期对照：my_move 与 std::move 对同一表达式给出相同值类别 ——
namespace verify {
    struct S {};
    S a;
    using A = decltype(a);                     // 左值
    // 对左值：两者都产出右值引用类型
    using M1 = decltype(std::move(a));         // S&&
    using M2 = decltype(my_move(a));           // S&&
    static_assert(std::is_same_v<M1, M2>,      "std::move(a) 与 my_move(a) 类型一致");
    // 对右值：std::move(右值) 仍是右值引用（引用折叠 && && → &&）
    using R1 = decltype(std::move(S{}));
    using R2 = decltype(my_move(S{}));
    static_assert(std::is_same_v<R1, R2>,      "对临时对象的类型也一致");
    static_assert(std::is_rvalue_reference_v<decltype(std::move(a))>,
                 "move 的返回是右值引用——它只是'标记'，不搬资源");
}
