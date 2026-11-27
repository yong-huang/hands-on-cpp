#!/usr/bin/env bash
# =============================================================================
# 12 · 完美转发与引用折叠 —— 工厂/包装器 / 退化现场 / 折叠规则
# 用法: ./forwarding.sh [test|miss|fold|clean|all]   (默认 all)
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

do_test() {
    step "test" "完美转发验收：工厂零多余拷贝 / 左右值分流 / emplace 对照，ASan 在场"
    prepare
    $CXX $CXXFLAGS $ASANFLAGS -o "$BUILD/test_forwarding" test_forwarding.cpp
    "$BUILD/test_forwarding"
    ok "全部断言通过，ASan 零报告退出"
}

do_miss() {
    step "miss" "漏写 std::forward 的退化现场：同一包装器，右值进来也多付一次拷贝"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/miss_forward" miss_forward.cpp
    "$BUILD/miss_forward"
    ok "漏写 vs 正确的计数对比实证"
}

do_fold() {
    step "fold" "引用折叠四规则：四条 static_assert（编译通过即验证）"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/fold" fold.cpp
    "$BUILD/fold"
    ok "折叠规则与万能引用推导实证"
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD"
    ok "$BUILD/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        test)  do_test ;;
        miss)  do_miss ;;
        fold)  do_fold ;;
        clean) do_clean ;;
        all)   do_test; do_miss; do_fold ;;
        *) echo "可用: test | miss | fold | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
