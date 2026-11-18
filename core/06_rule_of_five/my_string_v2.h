// my_string_v2.h —— Rule of Five 完整版 MyString：拷贝/移动全计数，noexcept 可开关
// 模板参数 NoexceptMove 决定移动构造/移动赋值是否带 noexcept：
//   BasicString<true>  = MyString      （正确姿势：vector 扩容时走移动）
//   BasicString<false> = FragileString （教学对照：扩容退化为拷贝）
// 计数器按实例化各持一份（BasicString<true> 与 <false> 的 static 互不相干）。
#pragma once
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <utility>

template <bool NoexceptMove>
class BasicString {
public:
    BasicString(const char* s = "")
        : size_(std::strlen(s)), data_(new char[size_ + 1]) {
        std::memcpy(data_, s, size_ + 1);
    }

    BasicString(const BasicString& other)               // ① 拷贝构造：深拷贝 + 计数
        : size_(other.size_), data_(new char[other.size_ + 1]) {
        std::memcpy(data_, other.data_, size_ + 1);
        ++copy_ctor_;
    }

    BasicString& operator=(const BasicString& other) {  // ② 拷贝赋值：四步纪律 + 计数
        if (this != &other) {
            char* fresh = new char[other.size_ + 1];
            std::memcpy(fresh, other.data_, other.size_ + 1);
            delete[] data_;
            data_ = fresh;
            size_ = other.size_;
            ++copy_assign_;
        }
        return *this;
    }

    // ③ 移动构造：窃取资源、源置空。noexcept 与否就是本实验的开关——
    //    vector 扩容时只信 noexcept 的移动（否则半路抛异常会弄坏"新旧两份都完好"的保证）
    BasicString(BasicString&& other) noexcept(NoexceptMove)
        : size_(std::exchange(other.size_, 0)),
          data_(std::exchange(other.data_, nullptr)) {
        ++move_ctor_;
    }

    BasicString& operator=(BasicString&& other) noexcept(NoexceptMove) {  // ④ 移动赋值
        if (this != &other) {                        // 守卫同样挡下自移动：对象原样保留
            delete[] data_;
            size_ = std::exchange(other.size_, 0);
            data_ = std::exchange(other.data_, nullptr);
            ++move_assign_;
        }
        return *this;
    }

    ~BasicString() { delete[] data_; ++dtor_; }      // ⑤ 析构：五件套收尾

    size_t size() const { return size_; }
    const char* c_str() const { return data_ ? data_ : ""; }   // 移动后源安全可读（空串）

    // —— 每个实例化一份的计数器 ——
    static size_t copy_ctor_, copy_assign_, move_ctor_, move_assign_, dtor_;
    static void reset() {
        copy_ctor_ = copy_assign_ = move_ctor_ = move_assign_ = dtor_ = 0;
    }
    static void report(const char* tag) {
        std::printf("  [%s] copy=%zu(+%zu=)  move=%zu(+%zu=)  dtor=%zu\n",
                    tag, copy_ctor_, copy_assign_, move_ctor_, move_assign_, dtor_);
    }

private:
    size_t size_;    // 与项目 4 同一暗坑：size_ 必须声明在 data_ 之前
    char* data_;
};

template <bool N> size_t BasicString<N>::copy_ctor_   = 0;
template <bool N> size_t BasicString<N>::copy_assign_ = 0;
template <bool N> size_t BasicString<N>::move_ctor_   = 0;
template <bool N> size_t BasicString<N>::move_assign_ = 0;
template <bool N> size_t BasicString<N>::dtor_        = 0;

using MyString      = BasicString<true>;    // 正确姿势
using FragileString = BasicString<false>;   // 教学对照：移动不带 noexcept
