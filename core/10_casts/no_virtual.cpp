// no_virtual.cpp —— 删掉基类虚函数后 dynamic_cast 编译失败的现场（由宏选择）
// dynamic_cast 依赖 RTTI，RTTI 挂在虚表上——没有虚函数的类没有虚表，也没有 RTTI。
struct Plain { long x; };
struct PlainDog : Plain { };

#ifdef TRY_DYNCAST_NONPOLY
int probe(Plain* p) {
    return dynamic_cast<PlainDog*>(p) != nullptr;   // ❌ source type is not polymorphic
}
#else
int probe(Plain* p) { return p != nullptr; }        // 对照：无转换，正常编译
#endif
