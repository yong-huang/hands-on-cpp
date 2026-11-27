#!/usr/bin/env bash
# =============================================================================
# 15 · 模板基础与特化 —— 手写 Stack<T> / Stack<bool> 位压缩 / 模板放 .cpp 链接错误
# 用法: ./stack_demo.sh [test|split|clean|all]   (默认 all)
# 依赖: clang++（Apple clang，macOS 自带）；内存错误检测走 ASan
# 说明: all 不自动 clean —— logs/ 里的链接报错就是教材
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
die()  { echo "  ❌ $*" >&2; exit 1; }

prepare() { mkdir -p "$BUILD" "$LOGS"; }

do_test() {
    step "test" "手写 Stack<T>：三类型实例化 + Stack<bool> 位压缩 sizeof 对照，ASan 在场"
    prepare
    $CXX $CXXFLAGS $ASANFLAGS -o "$BUILD/test_stack" test_stack.cpp
    "$BUILD/test_stack"
    ok "全部断言通过，ASan 零报告退出"
}

do_split() {
    step "split" "模板定义放 .cpp：链接期 undefined symbol 现场 + 头文件修复"
    prepare

    step "broken" "只有声明可见 → 实例化失败 → undefined symbol"
    $CXX $CXXFLAGS -c cpp_split/broken.cpp -o "$BUILD/broken.o"
    # 预期失败：链接必须挂，报错原文落盘
    if $CXX $CXXFLAGS -o "$BUILD/broken_demo" "$BUILD/broken.o" cpp_split/main_broken.cpp \
        >"$LOGS/tpl_in_cpp_error.txt" 2>&1; then
        die "模板放 .cpp 竟然链接成功，与教学预期不符，人工检查"
    fi
    grep -q "Undefined symbols" "$LOGS/tpl_in_cpp_error.txt" \
        || die "报错文本里没有 Undefined symbols 关键词，人工检查"
    ok "链接错误复现，报错原文已存 logs/tpl_in_cpp_error.txt"
    grep -m1 -A1 "Undefined" "$LOGS/tpl_in_cpp_error.txt" | sed 's/^/  │ /' || true

    step "fixed" "修复：模板定义搬回头文件（或 extern template 控制实例化位置）"
    $CXX $CXXFLAGS -o "$BUILD/fixed_demo" cpp_split/main_fixed.cpp
    "$BUILD/fixed_demo"
    ok "头文件版实例化成功，退出码 0"
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD" "$LOGS"
    ok "$BUILD/ 与 $LOGS/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        test)  do_test ;;
        split) do_split ;;
        clean) do_clean ;;
        all)   do_test; do_split ;;
        *) echo "可用: test | split | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
