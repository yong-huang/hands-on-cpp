#!/usr/bin/env bash
# =============================================================================
# 04 · 拷贝控制三法则 —— 浅拷贝事故现场 / 编译器拒绝传值拷贝构造 / 手写 MyString 自测
# 用法: ./my_string.sh [break|test|clean|all]   (默认 all)
# 依赖: clang++（Apple clang，macOS 自带）；泄漏与内存错误检测走 ASan
# 说明: all 不自动 clean —— logs/ 里的 ASan 报告与编译报错就是本实验的教材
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

do_break() {
    step "break" "浅拷贝事故现场 ×2：ASan 各抓一例，报错原文落盘 logs/"
    prepare

    step "accident-1" "b = a 浅拷贝 → 双重释放"
    $CXX $CXXFLAGS $ASANFLAGS -DDEMO_DOUBLE_FREE -o "$BUILD/bad_df" bad_string.cpp
    # 预期失败：double-free 必须被 ASan 抓到
    if "$BUILD/bad_df" >"$LOGS/asan_double_free.txt" 2>&1; then
        die "DEMO_DOUBLE_FREE 竟以 0 退出，double-free 没被抓到，人工检查"
    fi
    grep -q "double-free" "$LOGS/asan_double_free.txt" \
        || die "asan_double_free.txt 里没有 double-free 关键词，人工检查"
    ok "double-free 被捕获，报告已存 logs/asan_double_free.txt"
    grep -m1 "ERROR" "$LOGS/asan_double_free.txt" | sed 's/^/  │ /' || true

    step "accident-2" "浅拷贝后原对象先释放 → use-after-free"
    $CXX $CXXFLAGS $ASANFLAGS -DDEMO_UAF -o "$BUILD/bad_uaf" bad_string.cpp
    if "$BUILD/bad_uaf" >"$LOGS/asan_uaf.txt" 2>&1; then
        die "DEMO_UAF 竟以 0 退出，use-after-free 没被抓到，人工检查"
    fi
    grep -q "heap-use-after-free" "$LOGS/asan_uaf.txt" \
        || die "asan_uaf.txt 里没有 heap-use-after-free 关键词，人工检查"
    ok "use-after-free 被捕获，报告已存 logs/asan_uaf.txt"
    grep -m1 "ERROR" "$LOGS/asan_uaf.txt" | sed 's/^/  │ /' || true

    step "by-value" "拷贝构造传值版本：编译器直接拒绝（无限递归风险）"
    # 预期失败：编译必须报错，报错原文落盘
    if $CXX $CXXFLAGS -DTRY_BY_VALUE -o "$BUILD/by_value" bad_string.cpp \
        >"$LOGS/ctor_by_value_error.txt" 2>&1; then
        die "传值拷贝构造竟编译通过，与语言规则不符，人工检查"
    fi
    grep -qi "reference\|copy" "$LOGS/ctor_by_value_error.txt" \
        || die "报错文本里没有 reference/copy 关键词，人工检查"
    ok "编译器拒绝传值拷贝构造，报错已存 logs/ctor_by_value_error.txt"
    sed -n 's/^/  │ /p' "$LOGS/ctor_by_value_error.txt" | head -2
}

do_test() {
    step "test" "手写 MyString 自测：深拷贝 / 自赋值 / 链式 / 传值返回 / 容器，ASan 在场"
    prepare
    $CXX $CXXFLAGS $ASANFLAGS -o "$BUILD/test_my_string" test_my_string.cpp
    "$BUILD/test_my_string"
    ok "全部断言通过，ASan 零报告退出 —— 三法则实现达标"
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD" "$LOGS"
    ok "$BUILD/ 与 $LOGS/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        break) do_break ;;
        test)  do_test ;;
        clean) do_clean ;;
        all)   do_break; do_test ;;
        *) echo "可用: break | test | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
