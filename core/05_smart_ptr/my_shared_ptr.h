// my_shared_ptr.h —— 手写简化版 MySharedPtr：引用计数 + 归零释放
// 真实 shared_ptr 的控制块还含 weak 计数与删除器，这里只保留教学核心：对象指针 + 计数指针。
// RAII 的体现：资源的命运完全绑定在对象生命周期上——构造 acquiring，析构 releasing。
#pragma once
#include <cstddef>
#include <utility>

template <typename T>
class MySharedPtr {
public:
    explicit MySharedPtr(T* p = nullptr)
        : ptr_(p), count_(p ? new int(1) : nullptr) {}   // 构造：计数从 1 起步

    MySharedPtr(const MySharedPtr& other)                // 拷贝：共享资源，计数 +1
        : ptr_(other.ptr_), count_(other.count_) {
        if (count_) ++*count_;
    }

    MySharedPtr& operator=(const MySharedPtr& other) {   // 拷贝赋值：先释放自己，再共享对方
        if (this != &other) {                            // 自赋值检查（同项目 4 的纪律）
            release();
            ptr_ = other.ptr_;
            count_ = other.count_;
            if (count_) ++*count_;
        }
        return *this;
    }

    MySharedPtr(MySharedPtr&& other) noexcept            // 移动：窃取资源，源置空（计数不变）
        : ptr_(other.ptr_), count_(other.count_) {
        other.ptr_ = nullptr;
        other.count_ = nullptr;
    }

    MySharedPtr& operator=(MySharedPtr&& other) noexcept {
        if (this != &other) {
            release();
            ptr_ = std::exchange(other.ptr_, nullptr);
            count_ = std::exchange(other.count_, nullptr);
        }
        return *this;
    }

    ~MySharedPtr() { release(); }                        // 析构：计数 -1，归零才真正释放

    int use_count() const { return count_ ? *count_ : 0; }
    T* get() const { return ptr_; }
    T& operator*() const { return *ptr_; }
    T* operator->() const { return ptr_; }
    void reset() { release(); }                          // 主动放弃所有权

private:
    void release() {                                     // 计数归零：对象与计数一起释放
        if (count_ && --*count_ == 0) {
            delete ptr_;
            delete count_;
        }
        ptr_ = nullptr;
        count_ = nullptr;
    }

    T* ptr_;       // 指向共享的对象
    int* count_;   // 指向堆上的共享计数（本实现的"控制块"）
};
