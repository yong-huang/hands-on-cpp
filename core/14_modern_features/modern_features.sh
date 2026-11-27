#!/usr/bin/env bash
# =============================================================================
# 14 · 现代语言特性包 —— 推导 12 组 / 编译期 fib / C++11/14 合集
# 用法: ./modern_features.sh [deduction|constexpr|misc|clean|all]   (默认 all)
# 依赖: clang++（Apple clang，macOS 自带）
# 说明: all 不自动 clean —— logs/ 里的对照编译报错就是教材
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

CXX="clang++"
CXXFLAGS="-std=c++20 -Wall -Wextra"
BUILD=build
LOGS=logs

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
note() { echo "  ⚠️  $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

prepare() { mkdir -p "$BUILD" "$LOGS"; }

do_deduction() {
    step "deduction" "auto/decltype 推导 12 组：static_assert 编译期全验（能编译=全对）"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/deduction" deduction.cpp
    "$BUILD/deduction"
    ok "12 条 static_assert 成立"
}

do_constexpr() {
    step "constexpr" "编译期 fib：数组大小 + 模板实参；去掉 constexpr 直接编译失败的对照"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/constexpr_demo" constexpr.cpp
    "$BUILD/constexpr_demo" </dev/null | tee /tmp/lab14_fib.txt
    grep -q "fib(20)=6765" /tmp/lab14_fib.txt || die "编译期 fib 结果不符，人工检查"

    step "not-constexpr" "对照：同文件把 constexpr 去掉 → 数组大小处编译失败"
    sed 's/constexpr long long fib/long long fib/' constexpr.cpp > "$BUILD/not_constexpr.cpp"
    # 预期失败：编译必须报错，报错原文落盘
    if $CXX $CXXFLAGS -fsyntax-only "$BUILD/not_constexpr.cpp" \
        >"$LOGS/not_constexpr_error.txt" 2>&1; then
        die "去掉 constexpr 竟然编译通过，与教学预期不符，人工检查"
    fi
    grep -q "error" "$LOGS/not_constexpr_error.txt" \
        || die "报错文本里没有 error 关键词，人工检查"
    ok "编译失败现场已存 logs/not_constexpr_error.txt"
    grep -m1 "error" "$LOGS/not_constexpr_error.txt" | sed 's/^/  │ /' || true
}

do_misc() {
    step "misc" "C++11/14 合集：enum class / nullptr / 类内初始化 / range-for / 泛型 lambda"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/misc" misc.cpp
    "$BUILD/misc"
    ok "合集断言全部通过"
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD" "$LOGS"
    ok "$BUILD/ 与 $LOGS/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        deduction) do_deduction ;;
        constexpr) do_constexpr ;;
        misc)      do_misc ;;
        clean)     do_clean ;;
        all)       do_deduction; do_constexpr; do_misc ;;
        *) echo "可用: deduction | constexpr | misc | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
