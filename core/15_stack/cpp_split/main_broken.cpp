// main_broken.cpp —— 使用方：只有声明可见 → 实例化时找不到定义 → 链接期 undefined symbol
#include "broken.h"

int main() {
    StackInt<int> s;
    s.push(1);
    return s.top();
}
