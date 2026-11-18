// cycle.cpp —— 循环引用事故现场：shared_ptr 互指，析构永不执行
// 检测手段（macOS 无 LSan，见实验 3）：构造/析构计数——泄漏的定义级检测。
//   -DCYCLE_SHARED：shared_ptr 互指 → 构造 2、析构 0（泄漏）
//   -DCYCLE_WEAK  ：next 换成 weak_ptr → 构造 2、析构 2（环被打破）
#include <cstdio>
#include <memory>

static int constructed = 0;
static int destroyed = 0;

struct SharedNode {
    std::shared_ptr<SharedNode> next;   // 共享所有权：互指即互锁
    SharedNode() { ++constructed; }
    ~SharedNode() { ++destroyed; std::printf("  SharedNode 析构\n"); }
};

struct WeakNode {
    std::weak_ptr<WeakNode> next;       // 观察不持有：不增加引用计数
    WeakNode() { ++constructed; }
    ~WeakNode() { ++destroyed; std::printf("  WeakNode 析构\n"); }
};

int main() {
#ifdef CYCLE_SHARED
    std::printf("-- shared_ptr 互指成环 --\n");
    {
        auto a = std::make_shared<SharedNode>();
        auto b = std::make_shared<SharedNode>();
        a->next = b;
        b->next = a;                    // 环成形：a 计数 2（make+b 持有）、b 计数 2
        std::printf("  use_count: a=%ld b=%ld\n", a.use_count(), b.use_count());
    }                                   // 出作用域：各 -1 → 计数仍为 1，谁也不析构
    std::printf("constructed=%d destroyed=%d（destroyed=0 = 泄漏）\n", constructed, destroyed);
#endif

#ifdef CYCLE_WEAK
    std::printf("-- next 换成 weak_ptr：环被打破 --\n");
    {
        auto a = std::make_shared<WeakNode>();
        auto b = std::make_shared<WeakNode>();
        a->next = b;
        b->next = a;                    // weak 不增计数：a、b 计数均为 1
        if (auto locked = a->next.lock()) {   // 需要时临时升格为 shared_ptr
            std::printf("  weak lock 成功，仍可安全访问\n");
        }
    }                                   // 出作用域：计数 1→0，正常析构
    std::printf("constructed=%d destroyed=%d（destroyed=2 = 无泄漏）\n", constructed, destroyed);
#endif

#if !defined(CYCLE_SHARED) && !defined(CYCLE_WEAK)
    std::printf("用法：加 -DCYCLE_SHARED 或 -DCYCLE_WEAK 编译（由脚本驱动）\n");
#endif
    return 0;
}
