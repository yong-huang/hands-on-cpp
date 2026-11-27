// sfinae_vs_cpp17.cpp —— 同一分流逻辑三写法：SFINAE / 标签分发 / if constexpr
// 关键对照：未选中分支含"非法代码"时——SFINAE 版两个函数都要能编译（普通 if 不行），
// if constexpr 版未选中分支直接丢弃（非法代码无所谓）。
#include <cstdio>
#include <string>
#include <type_traits>

#include "detect.h"

struct WithSerialize {
    std::string serialize() const { return "WithSerialize<42>"; }
};
struct Plain {
    int v = 7;
};

// ── 写法一：enable_if SFINAE（两个函数模板，一个匹配有 serialize 的）──
template <typename T>
std::enable_if_t<has_serialize_v<T>, std::string> dump(const T& t) {
    return t.serialize();                                   // 只在有 serialize 的 T 里编译
}

template <typename T>
std::enable_if_t<!has_serialize_v<T>, std::string> dump(const T& t) {
    return "plain:" + std::to_string(t.v);                  // 兜底版本
}

// ── 写法二：if constexpr（一个函数，未选中分支不编译）──
template <typename T>
std::string dump2(const T& t) {
    if constexpr (has_serialize_v<T>) {
        return t.serialize();
    } else {
        // 这个分支对 WithSerialize 是"非法代码"（没有 .v 成员）——但直接丢弃，不编译。
        // 对 Plain 则会被选中执行（故意多乘 2：14 证明走的是本分支）
        return "plain:" + std::to_string(t.v * 2);
    }
}

int main() {
    WithSerialize w;
    Plain p;

    const auto r1 = dump(w);          // SFINAE 版走 serialize
    const auto r2 = dump(p);          // SFINAE 版走 plain
    const auto r3 = dump2(w);         // if constexpr 版走 serialize
    const auto r4 = dump2(p);         // if constexpr 版走 plain

    std::printf("SFINAE       dump(w)=%s dump(p)=%s\n", r1.c_str(), r2.c_str());
    std::printf("if constexpr dump2(w)=%s dump2(p)=%s\n", r3.c_str(), r4.c_str());

    // r4=plain:14（乘 2）证明走的是 else 分支；r3 对 WithSerialize 走 if 分支——
    // 其 else 分支引用了不存在的 t.v，若是普通 if 会编译失败，if constexpr 直接丢弃
    if (r1 != "WithSerialize<42>" || r2 != "plain:7" || r3 != "WithSerialize<42>" || r4 != "plain:14") {
        std::fprintf(stderr, "断言失败：分流结果不符\n");
        return 1;
    }
    std::printf("断言通过：未选中分支可含非法代码（WithSerialize 编译 dump2 时 else 分支直接丢弃）\n");
    return 0;
}
