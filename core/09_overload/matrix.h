// matrix.h —— 运算符重载惯用法全家：+= 配 +、标量双方向乘、前置/后置 ++、operator<<
#pragma once
#include <cstddef>
#include <iosfwd>
#include <vector>

class Matrix {
public:
    Matrix() = default;
    Matrix(std::size_t r, std::size_t c, double init = 0.0)
        : r_(r), c_(c), data_(r * c, init) {}

    double& operator[](std::size_t i) { return data_[i]; }              // 下标：可写
    double operator[](std::size_t i) const { return data_[i]; }         // 下标：只读版本

    Matrix& operator+=(const Matrix& rhs) {                             // +=：就地改，返回引用
        for (std::size_t i = 0; i < data_.size(); ++i) data_[i] += rhs.data_[i];
        return *this;
    }
    Matrix& operator*=(double k) {
        for (double& v : data_) v *= k;
        return *this;
    }

    std::size_t size() const { return data_.size(); }
    std::size_t rows() const { return r_; }
    std::size_t cols() const { return c_; }

private:
    std::size_t r_ = 0, c_ = 0;
    std::vector<double> data_;
};

// 自由函数惯用法：+ 用"拷贝 lhs += rhs 再返回"（支持任意一侧的转换）
inline Matrix operator+(Matrix lhs, const Matrix& rhs) { lhs += rhs; return lhs; }

// 标量乘两个方向：Matrix * double 可以是成员，但 double * Matrix 只能是自由函数
// （成员运算符的左操作数必须是本类对象，double 不是）
inline Matrix operator*(Matrix m, double k) { m *= k; return m; }
inline Matrix operator*(double k, Matrix m) { m *= k; return m; }

// 前置 ++：先自加，返回自身引用（语义 = "加 1 后的你"）
inline Matrix& operator++(Matrix& m) {
    for (std::size_t i = 0; i < m.size(); ++i) m[i] += 1.0;
    return m;
}
// 后置 ++：占位 int 参数区分；先存旧值，返回旧值拷贝（语义 = "加 1 前的你"）
inline Matrix operator++(Matrix& m, int) {
    Matrix old = m;
    ++m;
    return old;
}

inline bool operator==(const Matrix& a, const Matrix& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (a[i] != b[i]) return false;
    return true;
}

// operator<< 只能是自由函数：左操作数是 ostream，不是 Matrix
std::ostream& operator<<(std::ostream& os, const Matrix& m);
