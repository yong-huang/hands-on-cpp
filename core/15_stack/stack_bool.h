// stack_bool.h —— 全特化 Stack<bool>：按位压缩存储（uint64 底座）
// 主模板对 bool 也合法（vector<bool> 底座），但每个 bool 仍占一个字节的存储语义；
// 特化版把 100 个 bool 压进 2 个 uint64 = 16 字节，sizeof 对照见 test_stack.cpp。
#pragma once
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

template <>
class Stack<bool> {
public:
    explicit Stack(bool) = delete;              // 防止误用（Stack<bool> b(true)）
    Stack() = default;

    void push(bool v) {
        const std::size_t idx = count_++;
        if (words_.size() * 64 <= idx) words_.push_back(0);
        if (v) words_[idx / 64] |= (std::uint64_t(1) << (idx % 64));
    }
    void pop() {
        if (empty()) throw std::out_of_range("Stack<bool>::pop on empty stack");
        --count_;
    }
    bool top() const {
        if (empty()) throw std::out_of_range("Stack<bool>::top on empty stack");
        return (words_[(count_ - 1) / 64] >> ((count_ - 1) % 64)) & 1;
    }
    bool empty() const { return count_ == 0; }
    std::size_t size() const { return count_; }

private:
    std::vector<std::uint64_t> words_;          // 100 位 → 2 个 uint64 = 16 字节
    std::size_t count_ = 0;
};
