#!/usr/bin/env bash
# =============================================================================
# 07 · 解剖 vtable —— 打印法 / 虚析构现场 / 构造期降级 / sizeof 布局断言
# 用法: ./vtable.sh [dump|dtor|ctor-vcall|layout|clean|all]   (默认 all)
# 依赖: clang++（Apple clang，macOS 自带）；内存错误检测走 ASan
# 说明: all 不自动 clean —— logs/ 里的两版析构对比输出就是教材，解剖完 clean
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

CXX="clang++"
CXXFLAGS="-std=c++20 -Wall -Wextra"
ASANFLAGS="-fsanitize=address"
BUILD=build
LOGS=logs

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
note() { echo "  ⚠️  $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

prepare() { mkdir -p "$BUILD" "$LOGS"; }

do_dump() {
    step "dump" "打印法解剖：vptr / 虚表项 / 经虚表调用验证行为"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/vtable_dump" vtable_dump.cpp
    "$BUILD/vtable_dump"
    ok "同类型对象共享 vtable、不同类型各自一份；虚表项行为与 override 对上"
    note "打印法用 *(void**)&obj 读对象首 8 字节，属实现层窥视，标准不承诺布局"
}

do_dtor() {
    step "dtor" "虚析构现场：非虚版析构链断裂（泄漏） vs 虚版完整析构链"
    prepare
    $CXX $CXXFLAGS $ASANFLAGS -DNO_VIRTUAL_DTOR -o "$BUILD/dtor_novirtual" dtor_demo.cpp
    "$BUILD/dtor_novirtual" | tee "$LOGS/dtor_novirtual.txt"
    grep -q "derived_dtors=0" "$LOGS/dtor_novirtual.txt" \
        || die "非虚析构版应呈现 derived_dtors=0，人工检查"

    $CXX $CXXFLAGS $ASANFLAGS -o "$BUILD/dtor_virtual" dtor_demo.cpp
    "$BUILD/dtor_virtual" | tee "$LOGS/dtor_virtual.txt"
    grep -q "derived_dtors=1" "$LOGS/dtor_virtual.txt" \
        || die "虚析构版应呈现 derived_dtors=1，人工检查"
    ok "同一 delete 语句：非虚版漏掉 ~DerivedDtor（extra 泄漏），虚版析构链完整"
    note "泄漏的检测口径是析构计数（macOS 无 LSan，同项目 3/5）；Linux 上 ASan+LSan 可直接报"
}

do_ctor_vcall() {
    step "ctor-vcall" "构造/析构中的虚调用降级 + 纯虚函数有函数体"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/ctor_vcall" ctor_vcall.cpp
    "$BUILD/ctor_vcall" | tee "$LOGS/ctor_vcall.txt"
    grep -q "Shape::hook（降级" "$LOGS/ctor_vcall.txt" \
        || die "构造期应出现 Shape::hook 降级输出，人工检查"
    ok "构造/析构中 vptr 逐层换表，虚调用逐层降级；纯虚函数体被派生类复用"
}

do_layout() {
    step "layout" "sizeof 布局断言：vptr 每对象一个，不随虚函数个数增长"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/test_vtable" test_vtable.cpp
    "$BUILD/test_vtable"
    ok "七条 static_assert 全部成立"
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD" "$LOGS"
    ok "$BUILD/ 与 $LOGS/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        dump)       do_dump ;;
        dtor)       do_dtor ;;
        ctor-vcall) do_ctor_vcall ;;
        layout)     do_layout ;;
        clean)      do_clean ;;
        all)        do_dump; do_dtor; do_ctor_vcall; do_layout ;;
        *) echo "可用: dump | dtor | ctor-vcall | layout | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
