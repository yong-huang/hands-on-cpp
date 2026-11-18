#!/usr/bin/env bash
# =============================================================================
# 05 · RAII 与智能指针 —— 手写 SharedPtr 全生命周期 / unique_ptr 不可拷贝 / 循环引用现场
# 用法: ./smart_ptr.sh [mechanics|unique-no-copy|cycle|clean|all]   (默认 all)
# 依赖: clang++（Apple clang，macOS 自带）；内存错误检测走 ASan
# 说明: all 不自动 clean —— logs/ 里的编译报错就是本实验的教材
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

do_mechanics() {
    step "mechanics" "手写 MySharedPtr 全生命周期 + unique_ptr 特性，ASan 在场"
    prepare
    $CXX $CXXFLAGS $ASANFLAGS -o "$BUILD/test_smart" test_smart.cpp
    "$BUILD/test_smart"
    ok "全部断言通过，ASan 零报告退出 —— 引用计数每一步都正确"
}

do_unique_no_copy() {
    step "unique-no-copy" "unique_ptr 拷贝：编译器直接拒绝（拷贝构造已 delete）"
    prepare
    # 预期失败：编译必须报错，报错原文落盘
    if $CXX $CXXFLAGS -DTRY_COPY_UNIQUE -o "$BUILD/try_copy" test_smart.cpp \
        >"$LOGS/unique_copy_error.txt" 2>&1; then
        die "unique_ptr 拷贝竟编译通过，与语言规则不符，人工检查"
    fi
    grep -q "deleted" "$LOGS/unique_copy_error.txt" \
        || die "报错文本里没有 deleted 关键词，人工检查"
    ok "编译器拒绝拷贝 unique_ptr（拷贝构造被隐式删除），报错已存 logs/unique_copy_error.txt"
    grep -m1 "error" "$LOGS/unique_copy_error.txt" | sed 's/^/  │ /' || true
}

do_cycle() {
    step "cycle" "循环引用现场：shared_ptr 互指（泄漏） vs weak_ptr 打破（干净）"
    prepare
    # macOS 无 LSan，泄漏检测用构造/析构计数（泄漏的定义级检测，同实验 3 口径）
    $CXX $CXXFLAGS -DCYCLE_SHARED -o "$BUILD/cycle_shared" cycle.cpp
    local out
    out="$("$BUILD/cycle_shared")"
    echo "$out" | sed 's/^/  │ /'
    echo "$out" | grep -q "destroyed=0" || die "CYCLE_SHARED 未呈现 destroyed=0，人工检查"

    $CXX $CXXFLAGS -DCYCLE_WEAK -o "$BUILD/cycle_weak" cycle.cpp
    out="$("$BUILD/cycle_weak")"
    echo "$out" | sed 's/^/  │ /'
    echo "$out" | grep -q "destroyed=2" || die "CYCLE_WEAK 未呈现 destroyed=2，人工检查"
    ok "同一段代码：shared 互指析构 0 次（泄漏），weak 打破后析构 2 次（干净）"
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD" "$LOGS"
    ok "$BUILD/ 与 $LOGS/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        mechanics)      do_mechanics ;;
        unique-no-copy) do_unique_no_copy ;;
        cycle)          do_cycle ;;
        clean)          do_clean ;;
        all)            do_mechanics; do_unique_no_copy; do_cycle ;;
        *) echo "可用: mechanics | unique-no-copy | cycle | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
