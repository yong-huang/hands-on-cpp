#!/usr/bin/env bash
# =============================================================================
# 10 · 四种类型转换与 RTTI —— 四 cast 各司其职 / const UB 现场 / 无虚函数拒绝 dynamic_cast
# 用法: ./casts.sh [demo|ub|novirtual|clean|all]   (默认 all)
# 依赖: clang++（Apple clang，macOS 自带）；UB 观察与错误检测走 ASan
# 说明: all 不自动 clean —— logs/ 里的编译报错就是教材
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

do_demo() {
    step "demo" "四种 cast 各司其职：static / dynamic（两条失败路径）/ const / reinterpret"
    prepare
    $CXX $CXXFLAGS $ASANFLAGS -o "$BUILD/casts" casts.cpp
    "$BUILD/casts" | tee "$LOGS/casts.txt"
    grep -q "抛 std::bad_cast" "$LOGS/casts.txt" \
        || die "引用版 dynamic_cast 失败路径未出现 bad_cast，人工检查"
    grep -q "nullptr（指针版失败路径）" "$LOGS/casts.txt" \
        || die "指针版 dynamic_cast 失败路径未出现，人工检查"
    ok "两条失败路径实测：指针版 nullptr、引用版抛 bad_cast"
}

do_ub() {
    step "ub" "const_cast 改真 const：UB 现场（两路读数不一致是典型症状）"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/const_ub" const_ub.cpp
    "$BUILD/const_ub" | tee "$LOGS/const_ub.txt"
    ok "现场已记录（结果不确定，本机打印两路读数对照）"
    note "真 const 写入在不同编译选项下可能段错误或读旧值——正确用法是只去标签不写对象"
}

do_novirtual() {
    step "novirtual" "无虚函数的类 dynamic_cast：编译器拒绝（RTTI 挂在虚表上）"
    prepare
    # 预期失败：编译必须报错，报错原文落盘
    if $CXX $CXXFLAGS -DTRY_DYNCAST_NONPOLY -c no_virtual.cpp -o "$BUILD/no_virtual.o" \
        >"$LOGS/dyncast_nonpoly_error.txt" 2>&1; then
        die "无虚函数的 dynamic_cast 竟然编译通过，与语言规则不符，人工检查"
    fi
    grep -q "not polymorphic" "$LOGS/dyncast_nonpoly_error.txt" \
        || die "报错文本里没有 not polymorphic 关键词，人工检查"
    ok "编译器拒绝非多态类型的 dynamic_cast，报错已存 logs/dyncast_nonpoly_error.txt"
    grep -m1 "error" "$LOGS/dyncast_nonpoly_error.txt" | sed 's/^/  │ /' || true
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD" "$LOGS"
    ok "$BUILD/ 与 $LOGS/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        demo)      do_demo ;;
        ub)        do_ub ;;
        novirtual) do_novirtual ;;
        clean)     do_clean ;;
        all)       do_demo; do_ub; do_novirtual ;;
        *) echo "可用: demo | ub | novirtual | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
