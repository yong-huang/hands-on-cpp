// dtor_demo.cpp —— 虚析构现场：delete 基类指针时，派生类析构执行与否由 virtual 决定
//   -DNO_VIRTUAL_DTOR：~DerivedDtor 不执行 → Derived 自己的堆资源泄漏
//                      （检测口径：析构计数，同项目 3/5——macOS 无 LSan）
//   默认（虚析构）：完整析构链 ~DerivedDtor → ~BaseDtor
// 关键设计：堆资源 extra 放在 Derived 里。若放在 Base，非虚版 ~BaseDtor 照样释放它，
// 演示就不成立——泄漏的恰恰是"派生类特有部分"。
#include <cstdio>

static int derived_dtors = 0;

#ifdef NO_VIRTUAL_DTOR
struct BaseDtor {
    ~BaseDtor() { std::printf("  ~BaseDtor\n"); }           // ❌ 析构非虚
};
#else
struct BaseDtor {
    virtual ~BaseDtor() { std::printf("  ~BaseDtor\n"); }   // ✅ 虚析构：驱动完整析构链
};
#endif

struct DerivedDtor : BaseDtor {
    int* extra = new int[20];   // Derived 特有的堆资源（Base 的析构够不着它）
    DerivedDtor() { std::printf("  DerivedDtor 构造（extra = 20 个 int）\n"); }
    ~DerivedDtor() {
        delete[] extra;
        ++derived_dtors;
        std::printf("  ~DerivedDtor（释放 extra）\n");
    }
};

int main() {
    std::printf("-- 通过基类指针删除派生类对象 --\n");
    {
        BaseDtor* p = new DerivedDtor();
        delete p;                       // 静态类型 BaseDtor：析构走静态类型还是动态类型？
    }
    std::printf("derived_dtors=%d\n", derived_dtors);

#ifdef NO_VIRTUAL_DTOR
    if (derived_dtors != 0) {
        std::fprintf(stderr, "断言失败：非虚析构版不应执行 ~DerivedDtor\n");
        return 1;
    }
    std::printf("断言通过：~DerivedDtor 一次没跑 —— Derived 的 extra 泄漏，只有 ~BaseDtor 执行\n");
#else
    if (derived_dtors != 1) {
        std::fprintf(stderr, "断言失败：虚析构版应完整执行 ~DerivedDtor\n");
        return 1;
    }
    std::printf("断言通过：析构链完整 ~DerivedDtor → ~BaseDtor，extra 正常释放\n");
#endif
    return 0;
}
