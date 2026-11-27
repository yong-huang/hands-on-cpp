// detect.h —— std::void_t 成员检测：has_serialize<T> 编译期探测
// 原理：void_t<Blob> 把任意类型洗成 void；若 Blob（T::serialize(...)）不存在，
// 替换失败被 SFINAE 吞掉（不报错），主模板（返回 false）兜底。
#pragma once
#include <type_traits>

// 主模板：默认"没有 serialize"（false）
template <typename T, typename = void>
struct has_serialize : std::false_type {};

// 偏特化：Blob 能算出 void 类型 → T 有 serialize 成员（true）
template <typename T>
struct has_serialize<T, std::void_t<decltype(std::declval<T&>().serialize())>>
    : std::true_type {};

template <typename T>
inline constexpr bool has_serialize_v = has_serialize<T>::value;
