// stack.h —— 手写泛型 Stack<T>：vector 底座，五件套接口
// 模板定义必须在头文件——原因见 cpp_split/ 的链接错误复现
#pragma once
#include <cstddef>
#include <stdexcept>
#include <vector>

template <typename T>
class Stack {
public:
    void push(const T& v) { data_.push_back(v); }
    void push(T&& v) { data_.push_back(std::move(v)); }   // 右值重载：移动进栈（项目 6）

    void pop() {
        if (empty()) throw std::out_of_range("Stack::pop on empty stack");
        data_.pop_back();
    }
    T& top() {
        if (empty()) throw std::out_of_range("Stack::top on empty stack");
        return data_.back();
    }
    const T& top() const {
        if (empty()) throw std::out_of_range("Stack::top on empty stack");
        return data_.back();
    }

    bool empty() const { return data_.empty(); }
    std::size_t size() const { return data_.size(); }

private:
    std::vector<T> data_;
};
