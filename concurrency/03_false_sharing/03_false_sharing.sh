#!/usr/bin/env bash
# =============================================================================
# 03 · 伪共享复现与消除 —— 同缓存行 / alignas(64) 隔离 / 线程本地累加 三版对比
# 用法: ./03_false_sharing.sh [bench|tsan|clean|all]   (默认 all)
# 依赖: clang++（Apple clang，macOS 自带），零安装
# 说明: all 不自动 clean —— logs/ 里的三次基准数据就是本实验的教材
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

CXX="clang++"
CXXFLAGS="-std=c++20 -Wall -Wextra"
TSAN="-fsanitize=thread"
BUILD=build
LOGS=logs

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
note() { echo "  ⚠️  $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

prepare() { mkdir -p "$BUILD" "$LOGS"; }

do_bench() {
    prepare
    step "bench" "三版对比基准：同缓存行 / alignas(64) 隔离 / 线程本地累加（连跑 3 次取数据）"
    $CXX $CXXFLAGS -O2 false_sharing.cpp -o "$BUILD/fs_bench"
    local i=1
    while [ "$i" -le 3 ]; do
        echo "--- 第 $i/3 次运行 ---" | tee -a "$LOGS/false_sharing_bench.log"
        if ! "$BUILD/fs_bench" bench 20000000 2>&1 | tee -a "$LOGS/false_sharing_bench.log"; then
            die "第 $i 次基准未达验收（packed/padded ≥ 1.5）——加大 iters 或排查机器负载后重跑"
        fi
        i=$((i + 1))
    done
    ok "3/3 次基准全部达标，数据已记录进 $LOGS/false_sharing_bench.log"
    note "比值随机器负载/温度波动：验收看比值不看绝对耗时，README 记录三次数据"
}

do_tsan() {
    prepare
    step "tsan" "正确性轮：三版守恒断言 + TSan 零告警（伪共享不是数据竞争）"
    $CXX $CXXFLAGS $TSAN -O0 -g false_sharing.cpp -o "$BUILD/fs_tsan"
    if ! "$BUILD/fs_tsan" tsan 200000 > "$LOGS/false_sharing_tsan.log" 2>&1; then
        die "TSan 轮失败，查 $LOGS/false_sharing_tsan.log"
    fi
    [ "$(grep -c 'WARNING: ThreadSanitizer' "$LOGS/false_sharing_tsan.log" || true)" -eq 0 ] \
        || die "TSan 告警，查 $LOGS/false_sharing_tsan.log"
    grep -m1 '^\[tsan\]' "$LOGS/false_sharing_tsan.log"
    ok "三版 TSan 零告警——伪共享是性能问题，不是正确性问题"
}

do_clean() {
    step "clean" "删除 build/ 与 logs/（跑一次 all 即可完整重建教材）"
    rm -rf "$BUILD" "$LOGS"
    ok "已清理"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        bench) do_bench ;;
        tsan)  do_tsan ;;
        clean) do_clean ;;
        all)   do_bench; do_tsan ;;
        *) echo "可用: bench | tsan | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
