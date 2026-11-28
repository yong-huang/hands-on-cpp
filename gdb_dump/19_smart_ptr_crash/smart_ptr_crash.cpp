// =============================================================================
// 19 · 智能指针误用 —— 所有权误解的两种死法
//   case A（参数 a）：两个 unique_ptr 接管同一裸指针 → 双重 delete → glibc 检测
//                     → abort（SIGABRT，exit 134）
//   case B（参数 b）：shared_ptr.get() 的裸指针逃逸 → reset 后继续用 → 确定性
//                     SIGSEGV（exit 139）
// 尺寸设计（两种死法各取所需）：
//   Widget       小对象（32B 块）：free 后进 tcache，第二次 delete 命中 tcache key
//                检测 → 当场 abort —— case A 要的正是"确定性拦截"；
//   HeavyWidget  大对象（256KB payload ≥ mmap 阈值 128KB）：operator new 走 mmap，
//                delete 即 munmap 整段归还内核，再读必崩 —— case B 要的正是
//                "悬垂必崩"（对照项目 9 小块 UAF 时崩时不崩的对照面）。
// =============================================================================
#include <cstdio>
#include <memory>

// case A 的主角：小对象，走 tcache 路径
struct Widget {
    int id = 0;
    char tag[16] = {};                 // 共 24B → 块尺寸 32B，tcache 范围内
    explicit Widget(int i) : id(i) {
        std::snprintf(tag, sizeof(tag), "w%d", i);
        std::printf("  Widget(%s) 构造 @%p\n", tag, (void*)this);
    }
    ~Widget() {
        std::printf("  ~Widget(%s) 析构 @%p\n", tag, (void*)this);
    }
};

// case B 的主角：payload 越过 mmap 阈值，delete 即 munmap
struct HeavyWidget {
    int id = 0;
    char payload[256 * 1024] = {};     // 256KB >> 128KB 阈值 → mmap 分配
    explicit HeavyWidget(int i) : id(i) {
        std::printf("  HeavyWidget(%d) 构造 @%p（payload 256KB，走 mmap）\n",
                    id, (void*)this);
    }
    ~HeavyWidget() {
        std::printf("  ~HeavyWidget(%d) 析构 @%p\n", id, (void*)this);
    }
};

// ---------------------------------------------------------------------------
// case A：双重所有权 → double delete → glibc tcache key 检测 → abort
// ---------------------------------------------------------------------------
void case_a_double_ownership() {
    std::printf("[A] 双重所有权：两个 unique_ptr 接管同一裸指针\n");
    auto* raw = new Widget(1);                     // 全场只 new 了一次
    std::printf("  raw = %p（只 new 了一次，却交了两份所有权）\n", (void*)raw);
    std::unique_ptr<Widget> a(raw);                // a 接管 raw
    std::unique_ptr<Widget> b(raw);                // b 也接管同一 raw —— 所有权重复
    std::printf("  a、b 都自认独占 raw；析构次序与构造相反：b 先 a 后\n");
}   /* ← 作用域收尾：b/a 的析构先后 operator delete 同一地址 → 检测 → abort */

// ---------------------------------------------------------------------------
// case B：get() 裸指针逃逸 → reset 释放后继续用 → SIGSEGV
// ---------------------------------------------------------------------------
void case_b_get_escape() {
    std::printf("[B] get() 裸指针逃逸：reset 之后继续用\n");
    std::shared_ptr<HeavyWidget> sp(new HeavyWidget(7));
    HeavyWidget* raw = sp.get();                   // 裸指针逃出所有权边界
    std::printf("  raw = %p 已存下（sp 仍是唯一所有者，引用计数 = 1）\n",
                (void*)raw);
    sp.reset();                                    // 计数 1→0：析构 + munmap
    std::printf("  sp.reset() 完成 —— payload 所在页已整段 munmap 归还内核\n");
    std::printf("  继续用 raw 读成员 —— 悬垂指针访问已 unmap 的地址\n");
    std::printf("  raw->id = %d\n", raw->id);      /* ← 悬垂读：页已归还内核 */
}

int main(int argc, char* argv[]) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);      // 崩前自述逐行落袋
    const char which = (argc > 1) ? argv[1][0] : '?';
    if (which == 'a') {
        case_a_double_ownership();
        std::printf("main: 不该走到这里\n");       // 永远到不了
    } else if (which == 'b') {
        case_b_get_escape();
        std::printf("main: 不该走到这里\n");       // 永远到不了
    } else {
        std::printf("用法: %s a|b（a=双重所有权 double delete，b=get() 逃逸）\n",
                    argc > 0 ? argv[0] : "smart_ptr_crash");
        return 2;
    }
    return 0;
}
