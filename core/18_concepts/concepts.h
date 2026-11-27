// concepts.h —— 自定义 concepts：requires 表达式探测成员 + 嵌套要求
#pragma once
#include <concepts>
#include <cstddef>

// HasSizeAndBegin：类型有 size() 与 begin()（容器式类型）
template <typename T>
concept HasSizeAndBegin = requires(T t) {
    t.size();
    t.begin();
};

// IsNumber：算术类型（标准 concept 组合）
template <typename T>
concept IsNumber = std::is_arithmetic_v<T>;

// 嵌套要求：要求值 + 要求类型（requires { { 表达式 } noexcept; requires 约束; }）
template <typename T>
concept SizedContainer = requires(T t) {
    { t.size() } -> std::convertible_to<std::size_t>;   // 表达式要求：返回类型约束
    requires HasSizeAndBegin<T>;                        // 嵌套要求：复用另一个 concept
};

// constrained arithmetic max（concept 限定模板——违规类型报错直指约束失败）
template <IsNumber T>
T concept_max(T a, T b) {
    return a > b ? a : b;
}
