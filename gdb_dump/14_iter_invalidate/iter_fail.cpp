#include <cstdio>       /* printf */
#include <cstring>      /* memset */
#include <vector>       /* vector */

/* 两种迭代器失效：erase 返回新起点可修，push_back 扩容搬移不可修。
   argv[1]=='e' 走 erase 失效（读已删节点的堆内存——tcache 静默或崩溃）
   其余走扩容失效（旧迭代器指向已 munmap 的旧数组——大概率 SIGSEGV） */
int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);   /* 无缓冲：崩溃前自述全部落袋（项目 4 教训） */
    char mode = (argc > 1) ? argv[1][0] : 'g';
    std::vector<int> v;
    /* 两种失效共用 mmap 级预置（详见 run.sh 与 README） */
    printf("v: size=%zu data=%p\n", v.size(), (void *)v.data());

    if (mode == 'e') {
        /* 先撑到 mmap 级别（40000 个 int = 160KB > 128KB 阈值）：
           这样的存储块 free 时直接 munmap，崩与不崩不再赌运气 */
        for (int i = 0; i < 40000; i++) v.push_back(i);
        auto it = v.begin() + 10;           /* 记下第 10 个元素的迭代器 */
        v.erase(v.begin());                 /* erase 失效：it 及之后全部左移 */
        printf("erase 后: *it = %d（it 未更新——读到的是左移后的旧邻居）\n", *it);
        while (!v.empty()) v.erase(v.begin());   /* 掏空全部元素 */
        v.shrink_to_fit();                  /* 释放存储：mmap 大块直接 munmap */
        printf("掏空并 shrink 后: data=%p（存储已归还内核）\n", (void *)v.data());
        printf("*it = %d\n", *it);          /* ← 崩溃点：旧迭代器指向已撤销的映射 */
        return 0;
    }

    /* 先撑到 mmap 级别（160KB）：扩容搬移后旧块 free 即 munmap，崩与不崩不赌运气 */
    for (int i = 0; i < 40000; i++) v.push_back(i);
    auto it = v.begin() + 10;               /* 旧迭代器：指向 160KB 数组的第 10 格 */
    printf("扩容前: data=%p *it=%d\n", (void *)v.data(), *it);
    for (int i = 40000; i < 80000; i++)
        v.push_back(i);                     /* ← 案发行：扩容搬移，旧 160KB 块被 munmap */
    printf("扩容后: data=%p（已搬家，旧块已归还内核）\n", (void *)v.data());
    printf("*it = %d\n", *it);              /* ← 崩溃点：解引用已撤销的旧地址 */
    return 0;
}
