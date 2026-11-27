// fixed.h —— 修复版：模板定义搬回头文件（使用方实例化时能见到完整定义）
// 另一条路是 extern template 抑制隐式实例化 + 在单一 TU 显式实例化——工程上用于控编译时间
#pragma once
#include <vector>

template <typename T>
class StackInt {
public:
    void push(int v) { (void)v; data_.push_back(v); }
    int top() const { return data_.empty() ? -1 : data_.back(); }
private:
    std::vector<int> data_;
};
