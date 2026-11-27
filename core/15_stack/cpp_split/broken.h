// broken.h —— 事故现场：模板声明放头文件，实现放 .cpp
// 模板按需实例化：使用方只看到声明，编译器不会生成代码——链接期 undefined symbol。
#pragma once

template <typename T>
class StackInt {          // 教学最小化：只有 int 一类，名字保留 StackInt 以示"这个模板"
public:
    void push(int v);     // 只有声明
    int top() const;
};
