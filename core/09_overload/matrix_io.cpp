// matrix_io.cpp —— operator<< 的实现（与 matrix.h 分开，保持头文件轻）
#include "matrix.h"
#include <ostream>

std::ostream& operator<<(std::ostream& os, const Matrix& m) {
    os << "[";
    for (std::size_t i = 0; i < m.size(); ++i) {
        if (i) os << " ";
        os << m[i];
    }
    return os << "]";
}
