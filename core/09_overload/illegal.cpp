// illegal.cpp —— 四个不可重载的运算符，由宏逐个触发编译错误（脚本断言每个都必须失败）
// clang 在语法层直接拒绝这些运算符名（实测报 error: expected a type）。
// 完整不可重载清单：.  .*  ::  ?:  以及 sizeof 不作为可重载运算符。
struct T {
#ifdef TRY_DOT
    T operator.();          // ❌ 成员访问运算符：重载它会破坏"访问成员"这一语言基础
#endif
#ifdef TRY_COND
    T operator?:(int);      // ❌ 三元条件：求值规则（短路 + 两分支类型）无法用函数语义表达
#endif
#ifdef TRY_SCOPE
    T operator::();         // ❌ 作用域解析：编译期名字查找机制，不是运行期操作
#endif
#ifdef TRY_SIZEOF
    T operator sizeof();    // ❌ sizeof：编译期常量，对象此时还不存在
#endif
};
