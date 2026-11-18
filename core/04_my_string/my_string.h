// my_string.h —— 手写 MyString：Rule of Three 完整套件
// 三法则：类需要自定义析构函数、拷贝构造函数、拷贝赋值运算符之一时，通常三个都需要。
// 根因是"析构说明资源要手动释放（char*），那么复制就必须复制资源本身而非指针"。
#pragma once
#include <cstddef>
#include <cstring>

class MyString {
public:
    MyString(const char* s = "")
        : size_(std::strlen(s)), data_(new char[size_ + 1]) {
        std::memcpy(data_, s, size_ + 1);
    }

    // 拷贝构造：深拷贝——分配自己的内存，复制内容而非指针。
    // 参数必须是引用：如果写成 MyString(const MyString other)，传参本身就要拷贝，
    // 拷贝又调用拷贝构造……无限递归，编译器直接拒绝（见脚本 break 步骤的实测报错）。
    MyString(const MyString& other)
        : size_(other.size_), data_(new char[other.size_ + 1]) {
        std::memcpy(data_, other.data_, size_ + 1);
    }

    // 拷贝赋值：四步纪律。
    MyString& operator=(const MyString& other) {
        if (this != &other) {                          // ① 自赋值检查：s = s 不能自杀
            char* fresh = new char[other.size_ + 1];   // ② 先分配新的（此时旧内存还完好）
            std::memcpy(fresh, other.data_, other.size_ + 1);
            delete[] data_;                            // ③ 再释放旧的
            data_ = fresh;
            size_ = other.size_;
        }
        return *this;                                  // ④ 返回引用，支持 a = b = c 链式
    }

    ~MyString() { delete[] data_; }                    // 三件套最后一件：释放资源

    size_t size() const { return size_; }
    const char* c_str() const { return data_; }
    char& operator[](size_t i) { return data_[i]; }    // 可写访问：给深拷贝断言用

private:
    // 注意顺序：成员按"声明顺序"初始化（与初始化列表的书写顺序无关），
    // size_ 必须声明在 data_ 之前，否则 data_(new char[size_+1]) 用的是未初始化的 size_
    size_t size_;
    char* data_;    // 指向堆内存的资源句柄——三法则存在的理由
};

// 验收断言：对象就是"一个指针 + 一个长度"，无隐藏成员
static_assert(sizeof(MyString) == sizeof(char*) + sizeof(size_t),
              "sizeof(MyString) 应等于两个成员之和");
