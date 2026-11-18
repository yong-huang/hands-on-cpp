// bad_string.cpp —— 浅拷贝事故现场，由宏选择；这是"不写三法则"的下场实录
//   -DDEMO_DOUBLE_FREE：浅拷贝后两个对象析构 → ASan 抓 double-free
//   -DDEMO_UAF        ：浅拷贝后原对象先释放   → ASan 抓 heap-use-after-free
#include <cstdio>
#include <cstring>

struct BadString {
    char* data;   // 裸指针成员：编译器生成的拷贝构造/赋值只复制指针本身（浅拷贝）
    size_t len;

    explicit BadString(const char* s)
        : data(new char[std::strlen(s) + 1]), len(std::strlen(s)) {
        std::memcpy(data, s, len + 1);
        std::printf("  BadString(\"%s\") 构造 data@%p\n", s, reinterpret_cast<void*>(data));
    }
    ~BadString() {
        std::printf("  ~BadString 释放 data@%p\n", reinterpret_cast<void*>(data));
        delete[] data;   // 两个对象的 data 指向同一块内存时，这里就是第二枪
    }
};

int main() {
#ifdef TRY_BY_VALUE
    struct BadByValue {
        // ❌ 拷贝构造的参数必须传引用：传值意味着"复制实参要先调拷贝构造"，无限递归
        BadByValue(const BadByValue other);
    };
#endif
#ifdef DEMO_DOUBLE_FREE
    std::printf("-- 现场：b = a 浅拷贝，作用域结束双重释放 --\n");
    BadString a("hello");
    {
        BadString b = a;   // ❌ 编译器默认拷贝：只复制指针值，data 与 a.data 相同
        std::printf("  b.data=%p（与 a.data 相同 = 浅拷贝）\n",
                    reinterpret_cast<void*>(b.data));
    }                      // b 析构：释放共享内存
    std::printf("  a 还持着已释放的指针，即将再次 delete →\n");
#endif

#ifdef DEMO_UAF
    std::printf("-- 现场：浅拷贝后原对象先死，活着的拷贝读已释放内存 --\n");
    auto* a = new BadString("hello");
    BadString b = *a;      // ❌ 浅拷贝：b.data == a->data
    delete a;              // 原对象释放共享内存
    std::printf("  b.data 内容 = %s（读已释放内存）→\n", b.data);
#endif

#if !defined(DEMO_DOUBLE_FREE) && !defined(DEMO_UAF)
    std::printf("用法：加 -DDEMO_DOUBLE_FREE 或 -DDEMO_UAF 编译（由脚本驱动）\n");
#endif
    return 0;
}
