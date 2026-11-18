#!/usr/bin/env bash
# =============================================================================
# 09 · 重载/重写/隐藏 + 运算符重载 —— 三合一对照 / Matrix 全套 / 不可重载运算符
# 用法: ./overload.sh [trio|matrix|illegal|clean|all]   (默认 all)
# 依赖: clang++（Apple clang，macOS 自带）；内存错误检测走 ASan
# 说明: all 不自动 clean —— logs/ 里四份"不可重载"报错原文就是教材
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

do_trio() {
    step "trio" "overload / override / hiding 三合一对照：同名字函数三种机制三种结果"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/trio" trio.cpp
    "$BUILD/trio" | tee "$LOGS/trio.txt"
    grep -q "Derived::g（隐藏" "$LOGS/trio.txt" && grep -q "Base::g" "$LOGS/trio.txt" \
        || die "hiding 对照输出不符，人工检查"
    ok "两条路径两种结果 + 动态绑定 + 重载选型 + final 封口，全部实测"
}

do_matrix() {
    step "matrix" "Matrix 运算符全套单测：+ / *（双方向）/ [] / ++（前置后置）/ << / =="
    prepare
    $CXX $CXXFLAGS $ASANFLAGS -o "$BUILD/test_matrix" test_matrix.cpp matrix_io.cpp
    "$BUILD/test_matrix"
    ok "全部断言通过，ASan 零报告退出"
}

do_illegal() {
    step "illegal" "四个不可重载运算符逐个编译：每一个都必须被编译器拒绝，报错落盘 logs/"
    prepare
    for v in TRY_DOT TRY_COND TRY_SCOPE TRY_SIZEOF; do
        # 预期失败：编译必须报错；意外通过或报错文本缺失都算实验失败
        if $CXX $CXXFLAGS -D$v -c illegal.cpp -o "$BUILD/illegal_$v.o" \
            >"$LOGS/illegal_$v.txt" 2>&1; then
            die "$v 竟然编译通过，与语言规则不符，人工检查"
        fi
        grep -q "error" "$LOGS/illegal_$v.txt" \
            || die "$v 的报错文本里没有 'error' 关键词，人工检查"
        ok "$v 被编译器拒绝，报错已存 logs/illegal_$v.txt"
        sed -n 's/^/  │ /p' "$LOGS/illegal_$v.txt" | head -1
    done
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD" "$LOGS"
    ok "$BUILD/ 与 $LOGS/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        trio)    do_trio ;;
        matrix)  do_matrix ;;
        illegal) do_illegal ;;
        clean)   do_clean ;;
        all)     do_trio; do_matrix; do_illegal ;;
        *) echo "可用: trio | matrix | illegal | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
