#!/usr/bin/env bash
# =============================================================================
# 17 · SFINAE、type traits 与 if constexpr —— void_t 检测 / 三写法对照 / enable_if 限定
# 用法: ./traits.sh [detect|clean|all]   (默认 all)
# 依赖: clang++（Apple clang，macOS 自带）
# 说明: all 不自动 clean —— logs/ 里的编译报错就是教材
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

do_detect() {
    step "detect" "三写法对照：SFINAE / if constexpr，含非法分支编译实验"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/sfinae_vs_cpp17" sfinae_vs_cpp17.cpp
    "$BUILD/sfinae_vs_cpp17"
    ok "has_serialize 探测 + 三写法行为一致"

    step "violation" "enable_if 限定：传 string 编译失败（报错原文落盘）"
    # 预期失败：编译必须报错
    if $CXX $CXXFLAGS -DVIOLATION_STRING -o "$BUILD/violation" only_number.cpp \
        >"$LOGS/enable_if_error.txt" 2>&1; then
        die "传 string 竟然编译通过，与教学预期不符，人工检查"
    fi
    grep -q "error" "$LOGS/enable_if_error.txt" \
        || die "报错文本里没有 error 关键词，人工检查"
    ok "违规调用被编译器拒绝，报错已存 logs/enable_if_error.txt"
    grep -m1 "error" "$LOGS/enable_if_error.txt" | sed 's/^/  │ /' || true

    $CXX $CXXFLAGS -o "$BUILD/only_number" only_number.cpp
    "$BUILD/only_number"
    ok "算术类型放行对照"
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD" "$LOGS"
    ok "$BUILD/ 与 $LOGS/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        detect) do_detect ;;
        clean)  do_clean ;;
        all)    do_detect ;;
        *) echo "可用: detect | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
