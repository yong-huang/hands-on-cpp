// broken_ref.cpp —— 教学事故现场之一：undefined symbol
// 编译能过（有声明满足编译器），链接必挂（没有实现体可接）。
int missing_function(int x);  // 声明存在，定义不存在

int main() {
    return missing_function(1);
}
