// forwarding.h —— 完美转发两件套：手写 make_unique 风格工厂 + 通用 invoke 包装器
// 万能引用 T&&/Args&& 只有在"类型推导发生"时才是转发引用——它能同时接左值与右值，
// 并通过引用折叠记住对方原来的类别（详见 demo.cpp 的四条 static_assert）。
#pragma once
#include <memory>
#include <utility>

// 手写 make_unique：完美转发实参 → 原地构造 T，一次分配一次构造
template <typename T, typename... Args>
std::unique_ptr<T> my_make_unique(Args&&... args) {
    return std::unique_ptr<T>(new T(std::forward<Args>(args)...));
}

// 通用 invoke：把实参原样（保持值类别）转交给可调用对象
template <typename F, typename... Args>
decltype(auto) invoke(F&& f, Args&&... args) {
    return std::invoke(std::forward<F>(f), std::forward<Args>(args)...);
}
