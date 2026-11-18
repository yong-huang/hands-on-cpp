// broken_dup.cpp —— 教学事故现场之二：duplicate symbol
// g_calls 已在 math_utils.cpp 定义；本文件再定义一次即违反 ODR（One Definition Rule）。
int g_calls = 999;
