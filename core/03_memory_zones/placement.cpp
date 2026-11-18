// placement.cpp —— placement new：在预分配内存上构造，析构必须手动配对
// 四条纪律：buffer 按对齐要求声明 / 手动调用析构 / 绝不 delete 该指针 / 内存可复用再构造
#include <cstdio>
#include <new>

struct Res {
    int id;
    explicit Res(int i) : id(i) { std::printf("  Res(%d) 构造 @ buffer\n", id); }
    ~Res() { std::printf("  Res(%d) 手动析构\n", id); }
    int value() const { return id * 10; }
};

alignas(Res) unsigned char buf[sizeof(Res) * 2];   // 对齐与尺寸都由语言保证

int main() {
    auto* a = new (buf) Res(1);                        // 只调构造，不分配内存
    auto* b = new (buf + sizeof(Res)) Res(2);

    // 断言：对象确实落在预分配 buffer 里，行为正常
    const bool in_buf = reinterpret_cast<unsigned char*>(a) == buf &&
                        reinterpret_cast<unsigned char*>(b) == buf + sizeof(Res);
    if (!in_buf || a->value() != 10 || b->value() != 20) {
        std::fprintf(stderr, "断言失败：placement new 未按预期落在 buffer 或行为异常\n");
        return 1;
    }
    std::printf("  断言通过：两个对象都落在预分配 buffer，value()=10/20\n");

    // delete a;  // ❌ 千万不要：buf 不是 new 来的，delete 等于把栈/bss 内存交给分配器（UB）
    a->~Res();                                          // ✅ 手动调用析构（唯一正确方式）
    b->~Res();

    std::printf("-- buffer 复用：原地再构造一个新对象 --\n");
    auto* c = new (buf) Res(3);                        // 旧对象已析构，同一块内存复用
    std::printf("  c->value()=%d\n", c->value());
    c->~Res();
    return 0;
}
