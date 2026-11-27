// main_fixed.cpp —— 修复版使用方：定义在头文件可见 → 实例化成功
#include "fixed.h"

int main() {
    StackInt<int> s;
    s.push(1);
    s.push(2);
    return s.top() == 2 ? 0 : 1;    // 断言 top()==2，退出码 0（脚本用 set -e）
}
