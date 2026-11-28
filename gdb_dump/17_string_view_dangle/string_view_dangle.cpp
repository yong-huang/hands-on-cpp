#include <cstdio>        /* printf / snprintf */
#include <cstring>       /* strcmp */
#include <string>        /* string */
#include <string_view>   /* string_view：只存 (ptr,len) 二元组，不持有内存 */
#include <vector>        /* vector<string> */

/* 256KB ≥ glibc mmap 阈值（默认 128KB）：这个大 string 的缓冲走 mmap 分配，
   free 时立即 munmap —— 页面直接从地址空间摘除，之后再读必然 SIGSEGV（确定性崩溃） */
static constexpr size_t kBig = 256 * 1024;

/* 造一个大 string：填充内容里埋"运行期拼出"的标记子串。
   完整标记（如 SVWEEP-TEMP-7749）编译期不存在于 .rodata（那里只有 %04d 格式），
   只有运行期堆副本才有 —— 后续 strings 取证用它与编译期副本区分（项目 15 同手法） */
static std::string MakeBigString(const char* prefix, int serial) {
    char tag[32];
    snprintf(tag, sizeof tag, "%s-%04d", prefix, serial);
    char unit[128];
    snprintf(unit, sizeof unit, "%s | filler 0123456789 abcdefghij padding\n", tag);
    std::string s;
    while (s.size() < kBig) {
        s += unit;   /* 倍增扩容：<128KB 的中间副本留在主堆（内容不会被清零） */
    }
    return s;        /* NRVO/移动：mmap 缓冲原样移交，不再发生内容拷贝 */
}

/* case A：临时绑定 —— 视图指向按值返回的临时 string，声明语句结束临时即析构 */
static void CaseTempBind() {
    std::string_view sv = MakeBigString("SVWEEP-TEMP", 7749);
    /* ↑ 临时 string 在本行末尾析构：mmap 堆块 free + munmap —— sv 从这一刻起已悬垂 */
    printf("A: 视图已绑定 (ptr=%p, len=%zu) —— 临时 string 已析构，马上读 sv[0]\n",
           (void*)sv.data(), sv.size());
    char c = sv[0];              /* ← 使用行：读悬垂视图首字符 → SIGSEGV */
    printf("A: sv[0]=%c（走不到）\n", c);
}

/* case B：容器元素析构 —— erase 析构元素，string 的堆缓冲随之释放 */
static void CaseElemErase() {
    std::vector<std::string> vs;
    vs.push_back(MakeBigString("SVWEEP-ELEM", 3312));
    std::string_view sv = vs[0];         /* 视图指向元素：引用语义，不拷贝内容 */
    printf("B: 视图已绑定 (ptr=%p, len=%zu) —— erase 将析构元素\n",
           (void*)sv.data(), sv.size());
    vs.erase(vs.begin());                /* 元素析构 → mmap 堆块 free + munmap */
    printf("B: erase 完成，vector 还剩 %zu 个元素，马上读 sv[0]\n", vs.size());
    char c = sv[0];              /* ← 使用行：SIGSEGV */
    printf("B: sv[0]=%c（走不到）\n", c);
}

/* case C（对照组，不崩）：push_back 扩容搬移 —— 只浅拷贝 string 对象，堆缓冲不动 */
static void CaseGrowSafe() {
    std::vector<std::string> vs;
    vs.push_back(MakeBigString("SVWEEP-GROW", 5566));
    std::string_view sv = vs[0];
    printf("C: 扩容前 (ptr=%p, len=%zu)\n", (void*)sv.data(), sv.size());
    vs.push_back(std::string("a small tail string"));   /* capacity 1→2：string 对象搬家 */
    printf("C: 扩容搬移后 sv 依然可读：sv.data=%p vs[0].data=%p（同址）first=|%.16s|\n",
           (void*)sv.data(), (void*)vs[0].data(), sv.data());
    printf("C: 对照结论：扩容只搬 32B 的 string 对象（ptr+size+cap 三元组），堆缓冲不动 → 不悬垂\n");
}

int main(int argc, char** argv) {
    setvbuf(stdout, NULL, _IONBF, 0);    /* 无缓冲：崩溃前把自述全部落袋 */
    if (argc >= 2 && strcmp(argv[1], "temp") == 0) CaseTempBind();
    else if (argc >= 2 && strcmp(argv[1], "elem") == 0) CaseElemErase();
    else if (argc >= 2 && strcmp(argv[1], "grow") == 0) CaseGrowSafe();
    else { fprintf(stderr, "用法: %s temp|elem|grow\n", argv[0]); return 2; }
    return 0;
}
