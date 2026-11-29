#!/usr/bin/env bash
# =============================================================================
# 02 · 线程生命周期与 RAII —— detach 悬垂 / terminate 处决 / guard 护航 / 成本与上限
# 用法: ./02_thread_lifecycle.sh [detach|terminate|cost|limit|clean|all] (默认 all)
# 依赖: clang++（Apple clang 自带 TSan/ASan，无需安装任何东西）
# 说明: all 不自动 clean —— build/ 与 logs/ 里的报告就是本实验的教材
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

# --- 实验一：detach 陷阱 ---
do_detach() {
    prepare
    step "detach-1" "坏版本 TSan 实弹：脱管线程与主线程的竞争窗口必须被抓出来"
    $CXX $CXXFLAGS $TSAN -O0 -g detach_trap.cpp -o "$BUILD/detach_bad_tsan"
    local report="$LOGS/detach_bad_tsan.log"
    # 预期失败：TSan 报完告警以 SIGABRT 收场——这正是"抓到了"
    sh -c "\"$BUILD/detach_bad_tsan\" bad > '$report' 2>&1" 2>/dev/null || true
    local races
    races=$(grep -c "WARNING: ThreadSanitizer: data race" "$report" || true)
    [ "$races" -ge 1 ] || die "TSan 一处竞态都没报——实验或工具失效，先排查"
    ok "TSan 捕获 ${races} 处 data race，报告已存 $report"
    note "首条 SUMMARY：$(grep -m1 'SUMMARY: ThreadSanitizer' "$report")"

    step "detach-2" "坏版本 ASan 实弹：纯悬垂访问（栈帧死后读取）由 stack-use-after-return 稳定检出"
    $CXX $CXXFLAGS -fsanitize=address -O0 -g detach_trap.cpp -o "$BUILD/detach_bad_asan"
    local areport="$LOGS/detach_bad_asan.log"
    # 预期失败：ASan 报 stack-use-after-return 后进程非零退出，告警本体在报告里
    sh -c "ASAN_OPTIONS=detect_stack_use_after_return=1 \"$BUILD/detach_bad_asan\" bad > '$areport' 2>&1" 2>/dev/null || true
    grep -q "stack-use-after-return" "$areport" || die "ASan 未检出悬垂访问，查 $areport"
    ok "ASan 检出 stack-use-after-return（detach 的致命后果），报告已存 $areport"

    step "detach-3" "坏版本 -O2 裸跑：经常什么都没发生——这就是 detach 陷阱的隐蔽性"
    $CXX $CXXFLAGS -O2 detach_trap.cpp -o "$BUILD/detach_bad_o2"
    "$BUILD/detach_bad_o2" bad
    note "没崩 ≠ 没错：行为未定义，崩不崩取决于时序与链接布局"

    step "detach-4" "修复版 TSan 实弹：jthread 不脱管 + stop_token 收尾，零告警"
    $CXX $CXXFLAGS $TSAN -O0 -g detach_trap.cpp -o "$BUILD/detach_fixed"
    if ! "$BUILD/detach_fixed" fixed > "$LOGS/detach_fixed_tsan.log" 2>&1; then
        die "修复版失败，查 $LOGS/detach_fixed_tsan.log"
    fi
    [ "$(grep -c 'WARNING: ThreadSanitizer' "$LOGS/detach_fixed_tsan.log" || true)" -eq 0 ] \
        || die "修复版有 TSan 告警，查 $LOGS/detach_fixed_tsan.log"
    grep -m1 '^\[fixed\]' "$LOGS/detach_fixed_tsan.log"
    ok "修复版零告警"
}

# --- 实验二：忘记 join 的代价与 join_guard ---
do_terminate() {
    prepare
    step "terminate-1" "坏版本：joinable 线程析构 = std::terminate，进程当场处决"
    $CXX $CXXFLAGS -O0 -g terminate_guard.cpp -o "$BUILD/tg_bad"
    local report="$LOGS/terminate_bad.log"
    # 预期失败：SIGABRT 正是本实验的教学目标——"抓到了"就是它该有的样子
    sh -c "\"$BUILD/tg_bad\" bad > '$report' 2>&1" 2>/dev/null || true
    grep -q "terminating" "$report" || die "没复现 std::terminate，查 $report"
    note "libc++abi 打出 terminating——joinable 线程析构不做隐式 join，是直接处决"
    grep -m1 '^\[bad\]' "$report" || true
    ok "std::terminate 复现，现场已存 $report"

    step "terminate-2" "修复版：join_guard 护航正常/提前 return/异常三条路径"
    $CXX $CXXFLAGS -O2 terminate_guard.cpp -o "$BUILD/tg_fixed"
    "$BUILD/tg_fixed" fixed
    ok "三条路径全部 join，RAII 兜底成立"

    step "terminate-3" "修复版 TSan 实弹：guard 的 join 与 worker 全程无竞争"
    $CXX $CXXFLAGS $TSAN -O0 -g terminate_guard.cpp -o "$BUILD/tg_fixed_tsan"
    if ! "$BUILD/tg_fixed_tsan" fixed > "$LOGS/terminate_fixed_tsan.log" 2>&1; then
        die "修复版 TSan 失败，查 $LOGS/terminate_fixed_tsan.log"
    fi
    [ "$(grep -c 'WARNING: ThreadSanitizer' "$LOGS/terminate_fixed_tsan.log" || true)" -eq 0 ] \
        || die "修复版有 TSan 告警，查 $LOGS/terminate_fixed_tsan.log"
    ok "修复版 TSan 零告警"
}

# --- 实验三：stop_token 响应 / 创建成本 ---
do_cost() {
    prepare
    step "cost-1" "stop_token 取消响应时间（断言 < 100ms）"
    $CXX $CXXFLAGS -O2 stop_cost.cpp -o "$BUILD/stop_cost"
    "$BUILD/stop_cost" stop

    step "cost-2" "线程创建成本基准：1 万次 create+join，结果记录进 $LOGS/thread_cost.log"
    "$BUILD/stop_cost" cost | tee "$LOGS/thread_cost.log"
    ok "基准可复跑：./02_thread_lifecycle.sh cost"
}

# --- 实验四：单进程可创建线程数上限 ---
do_limit() {
    prepare
    step "limit" "上限探测：挂起线程吃到 EAGAIN 或安全帽 4096，随后全员干净收尾"
    $CXX $CXXFLAGS -O2 stop_cost.cpp -o "$BUILD/stop_cost"
    "$BUILD/stop_cost" limit | tee "$LOGS/thread_limit.log"
    ok "探测数据已记录，探测过程自身零残留"
}

do_clean() {
    step "clean" "删除 build/ 与 logs/（跑一次 all 即可完整重建教材）"
    rm -rf "$BUILD" "$LOGS"
    ok "已清理"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        detach)    do_detach ;;
        terminate) do_terminate ;;
        cost)      do_cost ;;
        limit)     do_limit ;;
        clean)     do_clean ;;
        all)       do_detach; do_terminate; do_cost; do_limit ;;
        *) echo "可用: detach | terminate | cost | limit | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
