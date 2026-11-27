// broken.cpp —— 模板实现放 .cpp：本 TU 内没人用它 → 编译器不实例化任何代码
// → 其他 TU 使用时链接期 undefined symbol（这就是"模板放 .cpp"的经典事故）
#include "broken.h"

template <typename T>
void StackInt<T>::push(int v) { (void)v; }

template <typename T>
int StackInt<T>::top() const { return 0; }
// 注意：这里没有显式实例化（template class StackInt<int>;）——
// 若加上这行，符号会导出、链接反而能过（但只支持写死的那些类型）
