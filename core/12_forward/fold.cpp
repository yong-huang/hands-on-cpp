// fold.cpp —— 引用折叠四规则：两行类型别名 + 四条 static_assert
// 规则（只在"引用的引用"被合成时触发：模板推导/typedef/decltype）：
//   &  &  → &      &  && → &      && &  → &      && && → &&
// 记法：只要出现左值引用 &，折叠结果就是 &；全 && 才是 &&。
#include <cstdio>
#include <type_traits>

#include "counter.h"

using L = Widget&;    // 左值引用别名
using R = Widget&&;   // 右值引用别名

static_assert(std::is_same_v<L&,  Widget&>,  "& &   → &   （左值 + 左值）");
static_assert(std::is_same_v<L&&, Widget&>,  "& &&  → &   （左值 + 右值）");
static_assert(std::is_same_v<R&,  Widget&>,  "&& &  → &   （右值 + 左值）");
static_assert(std::is_same_v<R&&, Widget&&>, "&& && → &&  （右值 + 右值）");

// 万能引用的推导就是折叠规则的应用：传左值时 T = Widget&（折叠回 Widget&），
// 传右值时 T = Widget（无折叠，T&& 就是右值引用）
template <typename T>
void observe(T&&) {
    static_assert(std::is_same_v<T, Widget> || std::is_same_v<T, Widget&>,
                  "传左值推导 T = Widget&，传右值推导 T = Widget");
}

int main() {
    Widget w(1);
    observe(w);                    // 左值：T = Widget&
    observe(Widget(2));            // 右值：T = Widget
    std::printf("四条折叠规则 static_assert 全部成立；万能引用对左右值各推导一次\n");
    std::printf("记法：只要出现左值引用 &，折叠结果就是 &；全 && 才是 &&\n");
    return 0;
}
