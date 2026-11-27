#!/usr/bin/env bash
# =============================================================================
# 13 · lambda、闭包与可调用对象 —— 闭包等价类 / 悬空现场 / std::function 类型擦除
# 用法: ./lambda.sh [closure|dangling|callable|clean|all]   (默认 all)
# 依赖: clang++（Apple clang，macOS 自带）；悬空检测走 ASan
# 说明: all 不自动 clean —— logs/ 里的 ASan 报告就是教材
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

do_closure() {
    step "closure" "lambda 与手写等价闭包类：同输入同输出、mutable 改副本、引用捕获改本体"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/closure" closure.cpp
    "$BUILD/closure"
    ok "lambda = 编译器生成的闭包类，行为断言一致"
}

do_dangling() {
    step "dangling" "悬空现场：按引用捕获局部变量并逃逸（ASan 抓） vs 初始化捕获（干净）"
    prepare
    $CXX $CXXFLAGS $ASANFLAGS -DDANGLING -o "$BUILD/dangling" dangling.cpp
    if "$BUILD/dangling" >"$LOGS/asan_dangling.txt" 2>&1; then
        die "DANGLING 版本竟以 0 退出，use-after-free 没被抓到，人工检查"
    fi
    grep -q "use-after-free" "$LOGS/asan_dangling.txt" \
        || die "asan_dangling.txt 里没有 use-after-free 关键词，人工检查"
    ok "use-after-free 被捕获，报告已存 logs/asan_dangling.txt"
    grep -m1 "ERROR" "$LOGS/asan_dangling.txt" | sed 's/^/  │ /' || true

    $CXX $CXXFLAGS $ASANFLAGS -o "$BUILD/safe" dangling.cpp
    "$BUILD/safe"
    ok "初始化捕获（C++14）把所有权搬进闭包，闭包逃逸也干净"
}

do_callable() {
    step "callable" "std::function 类型擦除：lambda/函数指针/仿函数统一调用，ASan 在场"
    prepare
    $CXX $CXXFLAGS $ASANFLAGS -o "$BUILD/callable" callable.cpp
    "$BUILD/callable"
    ok "四种可调用对象统一断言通过"
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD" "$LOGS"
    ok "$BUILD/ 与 $LOGS/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        closure)  do_closure ;;
        dangling) do_dangling ;;
        callable) do_callable ;;
        clean)    do_clean ;;
        all)      do_closure; do_dangling; do_callable ;;
        *) echo "可用: closure | dangling | callable | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
