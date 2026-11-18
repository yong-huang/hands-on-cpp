#!/usr/bin/env bash
# =============================================================================
# 06 · Rule of Five —— noexcept 开关下的扩容搬运对比 / 隐式移动抑制 / 移动后状态
# 用法: ./rule_of_five.sh [realloc|suppress|moved|clean|all]   (默认 all)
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

prepare() { mkdir -p "$BUILD"; }

do_realloc() {
    step "realloc" "vector 扩容搬运：noexcept 有/无两版计数对比（本实验主角）"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/realloc_demo" realloc_demo.cpp
    "$BUILD/realloc_demo"
    ok "noexcept 版零拷贝完成扩容；去掉 noexcept 后同代码退化为拷贝"
}

do_suppress() {
    step "suppress" "隐式移动的抑制：声明拷贝构造后 std::move 退化为拷贝；=default 恢复"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/suppress_demo" suppress_demo.cpp
    "$BUILD/suppress_demo"
    ok "抑制与恢复行为均被计数器实证"
}

do_moved() {
    step "moved" "移动后状态：源置空 / 重新赋值 / 自移动守卫 / Rule of Zero 对照，ASan 在场"
    prepare
    $CXX $CXXFLAGS $ASANFLAGS -o "$BUILD/test_rule_of_five" test_rule_of_five.cpp
    "$BUILD/test_rule_of_five"
    ok "全部断言通过，ASan 零报告退出"
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD"
    ok "$BUILD/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        realloc)  do_realloc ;;
        suppress) do_suppress ;;
        moved)    do_moved ;;
        clean)    do_clean ;;
        all)      do_realloc; do_suppress; do_moved ;;
        *) echo "可用: realloc | suppress | moved | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
