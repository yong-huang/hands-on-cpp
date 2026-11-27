#!/usr/bin/env bash
# =============================================================================
# 11 · 值类别与 std::move 的本质 —— 三重载绑定实验 / 手写 my_move / 具名右值引用
# 用法: ./move_semantics.sh [bind|mymove|clean|all]   (默认 all)
# 依赖: clang++（Apple clang，macOS 自带）
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

CXX="clang++"
CXXFLAGS="-std=c++20 -Wall -Wextra"
BUILD=build

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
note() { echo "  ⚠️  $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

prepare() { mkdir -p "$BUILD"; }

do_bind() {
    step "bind" "三重载绑定实验：10 组表达式先预测后验证（10/10 命中）"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/value_categories" value_categories.cpp
    "$BUILD/value_categories" | tee /tmp/lab11_bind.txt
    grep -q "命中 10/10" /tmp/lab11_bind.txt || die "预测命中率未达 10/10，人工检查"
    ok "10/10 命中——左值/右值的判定口诀经实验校准"
}

do_mymove() {
    step "mymove" "手写 my_move 对照 std::move + 具名右值引用是左值"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/named_rref" named_rref.cpp
    "$BUILD/named_rref"
    # my_move.h 的全部 static_assert 在编译期生效——编译通过即验证
    $CXX $CXXFLAGS -fsyntax-only -x c++-header my_move.h
    ok "static_assert 全部成立：my_move 与 std::move 类型级一致"
    note "std::move 不移动任何东西——真正搬资源的是移动构造函数"
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD"
    ok "$BUILD/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        bind)  do_bind ;;
        mymove) do_mymove ;;
        clean) do_clean ;;
        all)   do_bind; do_mymove ;;
        *) echo "可用: bind | mymove | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
