// value_categories.cpp —— 三重载绑定实验：10 组表达式先预测再验证（10/10 命中）
// 判定口诀：能否取地址/是否具名 → 左值；即将销毁的临时/被 move 标记 → 右值。
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>

static int hits = 0;
static int total = 0;
static const char* g_tag = "";

struct Probe {
    std::string tag;
    explicit Probe(std::string t) : tag(std::move(t)) {}
    Probe operator+(const Probe& rhs) const { return Probe(tag + "+" + rhs.tag); }  // 返回值 → 纯右值
};

void f(Probe&)       { g_tag = "f(Probe&)"; }           // 只绑左值
void f(const Probe&) { g_tag = "f(const Probe&)"; }     // 兜底：const 左值 / const 右值
void f(Probe&&)      { g_tag = "f(Probe&&)"; }          // 右值专属

Probe make() { return Probe("make()返回值"); }           // 返回纯右值

// CHECK(expr, expected)：先写预测（注释里），编译运行后对答案
#define CHECK(expr, expected)                                          \
    do {                                                               \
        ++total;                                                       \
        f(expr);                                                       \
        bool hit = (std::strcmp(g_tag, expected) == 0);                \
        if (hit) ++hits;                                               \
        std::printf("%-2d %-24s → %-16s %s\n", total, #expr, g_tag,    \
                    hit ? "命中" : "✗ 预测错误");                       \
        if (!hit) return 1;                                            \
    } while (0)

int main() {
    Probe p("p");
    const Probe cp("const p");
    auto&& rr = Probe("具名右值引用");       // 右值引用绑定临时，但 rr 自身是左值！

    std::printf("== 10 组绑定实验（预测写在每组预期列）==\n");
    CHECK(p,                    "f(Probe&)");        // 1 具名变量 → 左值
    CHECK(std::move(p),         "f(Probe&&)");       // 2 move 标记 → 将亡值
    CHECK(Probe("临时"),         "f(Probe&&)");       // 3 临时对象 → 纯右值
    CHECK(p + p,                "f(Probe&&)");       // 4 运算结果（返回值）→ 纯右值
    CHECK(cp,                   "f(const Probe&)");  // 5 const 左值 → 不能绑 Probe&&
    CHECK(std::move(cp),        "f(const Probe&)");  // 6 const 右值 → 无 const&& 重载，退 const&
    CHECK(rr,                   "f(Probe&)");        // 7 具名右值引用本身是左值！
    CHECK(std::move(rr),        "f(Probe&&)");       // 8 再 move 一次才恢复右值身份
    CHECK(make(),               "f(Probe&&)");       // 9 函数返回值 → 纯右值
    CHECK(Probe("a").tag.size() ? Probe("b") : Probe("c"),
                                "f(Probe&&)");       // 10 三元表达式的临时 → 纯右值

    std::printf("命中 %d/%d\n", hits, total);
    if (hits != 10) { std::fprintf(stderr, "断言失败：预测命中率未达 10/10\n"); return 1; }
    std::printf("断言通过：10/10 —— 右值引用变量具名后即左值（第 7 组），move 才归还右值身份\n");
    return 0;
}
