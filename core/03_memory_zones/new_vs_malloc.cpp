// new_vs_malloc.cpp —— new 与 malloc 的三大区别：类型安全 / 调构造析构 / 失败行为
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

struct Widget {
    int id;
    char tag[8];
    Widget(int i) : id(i) {                          // new 会调这个；malloc 不会
        std::snprintf(tag, sizeof(tag), "w%d", i);
        std::printf("  Widget(%d) 构造\n", id);
    }
    ~Widget() { std::printf("  Widget(%d) 析构\n", id); }
};

int main() {
    std::printf("-- 区别一：类型安全 --\n");
    void* raw = std::malloc(sizeof(Widget));          // malloc 返回 void*，必须自己强转
    auto* p1 = static_cast<Widget*>(raw);
    auto* p2 = new Widget(1);                         // new 直接给出 Widget*，无强转
    std::printf("  malloc 得到的内存未经构造：id=%d（值不可依赖，本次恰好为 0）\n", p1->id);
    std::printf("  new 得到的对象已构造：  id=%d tag=%s\n", p2->id, p2->tag);

    std::printf("-- 区别二：构造与析构 --\n");
    std::free(raw);                                   // free 不调析构（这里没构造，正好配对）
    delete p2;                                        // delete 调析构——上面会打印 "Widget(1) 析构"

    std::printf("-- 区别三：失败行为 --\n");
    void* nullp = std::malloc(static_cast<size_t>(-1));   // 请求 SIZE_MAX：malloc 返回 NULL
    std::printf("  malloc 失败 → 返回空指针：%s\n", nullp == nullptr ? "NULL" : "非 NULL");
    std::free(nullp);
    volatile size_t overflow_count = size_t(-1) / 2;      // 运行期尺寸：×8 必然溢出 size_t
    try {
        auto* boom = new long long[overflow_count];       // 尺寸计算溢出 → 标准强制抛 bad_alloc
        delete[] boom;                                    // 到不了这里
    } catch (const std::bad_alloc& e) {
        std::printf("  new 失败 → 抛 std::bad_alloc：%s\n", e.what());
    }
    auto* gentle = new (std::nothrow) long long[overflow_count];  // 不抛版本：返回空指针
    std::printf("  new(std::nothrow) 失败返回：%s\n", gentle == nullptr ? "NULL" : "非空");
    delete[] gentle;
    return 0;
}
