#!/usr/bin/env bash
# =============================================================================
# 16 · 可变参数模板与折叠表达式 —— 递归 vs 折叠 / print 双版 / construct 原地构造
# 用法: ./variadic.sh [sum|print|construct|clean|all]   (默认 all)
# 依赖: clang++（Apple clang，macOS 自带）；内存错误检测走 ASan
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

CXX="clang++"
CXXFLAGS="-std=c++20 -Wall -Wextra"
ASANFLAGS="-fsanitize=address"
BUILD=build

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

prepare() { mkdir -p "$BUILD"; }

do_sum() {
    step "sum" "递归展开 vs 折叠表达式：求和对照 + 空包处理（+0 初始值）"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/sum" sum.cpp
    "$BUILD/sum"
    ok "两条路线结果一致，空包规则实证"
}

do_print() {
    step "print" "递归终止版 vs 折叠版打印：输出同构 + sizeof... 计数"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/print" print.cpp
    "$BUILD/print"
    ok "两版输出同构，sizeof... 实证"
}

do_construct() {
    step "construct" "手写 construct<T>(args...)：完美转发原地构造，计数断言零拷贝，ASan 在场"
    prepare
    $CXX $CXXFLAGS $ASANFLAGS -o "$BUILD/construct" construct.cpp
    "$BUILD/construct"
    ok "int 右值左值三类实参的转发行为全部断言通过"
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD"
    ok "$BUILD/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        sum)       do_sum ;;
        print)     do_print ;;
        construct) do_construct ;;
        clean)     do_clean ;;
        all)       do_sum; do_print; do_construct ;;
        *) echo "可用: sum | print | construct | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
