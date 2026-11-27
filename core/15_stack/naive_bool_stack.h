// naive_bool_stack.h —— 对照组：每个 bool 老老实实占一个字节
#pragma once
#include <cstddef>
#include <stdexcept>

class NaiveBoolStack {
public:
    static constexpr std::size_t kMax = 100;    // 固定容量，与特化版等容量对比

    void push(bool v) {
        if (count_ >= kMax) throw std::out_of_range("NaiveBoolStack full");
        bits_[count_++] = v;
    }
    void pop() {
        if (empty()) throw std::out_of_range("NaiveBoolStack empty");
        --count_;
    }
    bool top() const {
        if (empty()) throw std::out_of_range("NaiveBoolStack empty");
        return bits_[count_ - 1];
    }
    bool empty() const { return count_ == 0; }
    std::size_t size() const { return count_; }

private:
    bool bits_[kMax];                           // 100 字节，一位一个
    std::size_t count_ = 0;
};
