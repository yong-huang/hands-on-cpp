#!/usr/bin/env bash
# =============================================================================
# 18 · C++20 Concepts —— requires 表达式 / 报错体验对比 / abbreviated 语法
# 用法: ./concepts_demo.sh [demo|violation|clean|all]   (默认 all)
# 依赖: clang++（Apple clang，macOS 自带；-std=c++20）
# 说明: all 不自动 clean —— logs/ 里 SFINAE 与 concept 的报错文案对比就是教材
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

CXX="clang++"
CXXFLAGS="-std=c++20 -Wall -Wextra"
BUILD=build
LOGS=logs

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

prepare() { mkdir -p "$BUILD" "$LOGS"; }

do_demo() {
    step "demo" "concept 限定放行 + 容器式探测 + abbreviated 语法"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/constrained" constrained.cpp
    "$BUILD/constrained"
    $CXX $CXXFLAGS -o "$BUILD/auto_syntax" auto_syntax.cpp
    "$BUILD/auto_syntax"
    ok "两组断言全部通过"
}

do_violation() {
    step "violation" "违规类型：SFINAE vs concept 报错文案对比（落盘 logs/）"
    prepare
    # 预期失败 ×2：SFINAE 版报晦涩的 no matching function；concept 版直指 constraints not satisfied
    $CXX $CXXFLAGS -DVIOLATION_STRING -fsyntax-only constrained.cpp \
        >"$LOGS/concept_error.txt" 2>&1 || true
    if grep -q "constraints not satisfied" "$LOGS/concept_error.txt"; then
        ok "concept 版报错直指约束失败（constraints not satisfied）"
    else
        note "concept 版报错文案与本机 clang 版本有关，原文已存 logs/concept_error.txt"
    fi
    grep -m1 "error" "$LOGS/concept_error.txt" | sed 's/^/  │ /' || true
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD" "$LOGS"
    ok "$BUILD/ 与 $LOGS/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        demo)      do_demo ;;
        violation) do_violation ;;
        clean)     do_clean ;;
        all)       do_demo; do_violation ;;
        *) echo "可用: demo | violation | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
