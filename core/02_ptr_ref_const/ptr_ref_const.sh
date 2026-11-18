#!/usr/bin/env bash
# =============================================================================
# 02 · 指针、引用与 const 语义 —— const 矩阵 / 数组退化 / 指针算术
# 用法: ./ptr_ref_const.sh [build|break|clean|all]   (默认 all)
# 依赖: clang++（Apple clang，macOS 自带）
# 说明: all 不自动 clean —— build/ 与 logs/ 里的产物就是本实验的教材，
#       解剖完再手动执行 ./ptr_ref_const.sh clean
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

do_build() {
    step "build" "编译四个程序并运行——static_assert 编译通过本身就是断言成立"
    prepare
    for f in const_readonly alias decay arith; do
        $CXX $CXXFLAGS -o "$BUILD/$f" "$f.cpp"
        ok "编译 $f.cpp 通过（内部 static_assert 全部成立）"
    done

    step "run" "依次执行，观察别名地址 / 退化类型 / 指针算术偏移"
    "$BUILD/const_readonly"
    "$BUILD/alias"
    "$BUILD/decay"
    "$BUILD/arith"   # 内部断言：+1 偏移逐字节等于 sizeof(T)，失败即非零退出
    ok "arith 偏移断言通过"
}

do_break() {
    step "break" "五处穿透 const 的真实违规逐个编译——每一处必须失败，报错原文落盘 logs/"
    prepare
    for n in 1 2 3 4 5; do
        # 预期失败：编译必须报错；意外通过或报错文本缺失都算实验失败
        if $CXX $CXXFLAGS -DVIOLATION_$n -o "$BUILD/violation_$n" const_violations.cpp \
            >"$LOGS/const_violation_$n.txt" 2>&1; then
            die "VIOLATION_$n 竟然编译通过，与教学预期不符，人工检查"
        fi
        grep -q "error" "$LOGS/const_violation_$n.txt" \
            || die "VIOLATION_$n 的报错文本里没有 'error' 关键词，人工检查"
        ok "VIOLATION_$n 被编译器拒绝，报错已存 logs/const_violation_$n.txt"
        sed -n 's/^/  │ /p' "$LOGS/const_violation_$n.txt" | head -2
    done

    step "base" "同一文件不带宏：全部违规被 #ifdef 挡住，正常编译运行"
    $CXX $CXXFLAGS -o "$BUILD/const_violations" const_violations.cpp
    "$BUILD/const_violations"
    ok "违规点全部处于宏控制之下，基线干净"
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD" "$LOGS"
    ok "$BUILD/ 与 $LOGS/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        build)  do_build ;;
        break)  do_break ;;
        clean)  do_clean ;;
        all)    do_build; do_break ;;
        *) echo "可用: build | break | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
