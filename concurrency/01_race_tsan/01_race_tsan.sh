#!/usr/bin/env bash
# =============================================================================
# 01 · 竞态复现与 TSan 定位 —— 三类数据竞争坏改对照 / 薛定谔 bug / 修复守恒
# 用法: ./01_race_tsan.sh [race|torn|lazy|fixed|clean|all]   (默认 all)
# 依赖: clang++（Apple clang 自带 -fsanitize=thread，无需安装任何东西）
# 说明: all 不自动 clean —— build/ 与 logs/ 里的 TSan 报告就是本实验的教材，
#       解剖完再手动执行 ./01_race_tsan.sh clean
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

# --- 每个实验的通用三拍：坏版 TSan 抓 → 裸跑看薛定谔 → 修版 TSan 清 ---
# $1=源文件  $2=短名  $3=TSan 报告落盘文件名
run_experiment() {
    local src="$1" name="$2" report="$LOGS/$3"
    prepare

    step "$name-1" "坏版本 TSan 实弹：竞态必须被工具报出来，而不是靠运气复现"
    $CXX $CXXFLAGS $TSAN -O0 -g "$src" -o "$BUILD/${name}_bad"
    # 预期失败：Apple TSan 报完告警后进程以 SIGABRT 收场 —— 这正是"抓到了"的样子。
    # sh -c 包一层让异常退出在内层收敛，|| true 吞掉退出码；race 告警全部留在 $report 里
    sh -c "\"$BUILD/${name}_bad\" bad > '$report' 2>&1" 2>/dev/null || true
    local races
    races=$(grep -c "WARNING: ThreadSanitizer: data race" "$report" || true)
    [ "$races" -ge 1 ] || die "$name: TSan 一处竞态都没报 —— 工具或实验失效，先排查"
    ok "TSan 捕获 ${races} 处 data race，报告已存 $report"
    grep -m1 '^\[bad\]' "$report" || true
    note "首条 SUMMARY：$(grep -m1 'SUMMARY: ThreadSanitizer' "$report")"

    step "$name-2" "薛定谔对照：同一份坏代码，-O2 裸跑（无 TSan）经常看起来一切正常"
    $CXX $CXXFLAGS -O2 "$src" -o "$BUILD/${name}_bad_o2"
    "$BUILD/${name}_bad_o2" bad
    note "结果每次运行都不同：这就是竞态'低频、难复现、上线才炸'的根源"

    step "$name-3" "修复版 TSan 实弹：同一命令必须零告警，且守恒断言全过"
    $CXX $CXXFLAGS $TSAN -O0 -g "$src" -o "$BUILD/${name}_fixed"
    # 修复版输出也落盘："零告警"要变成可检查的断言，不是"看着没报"
    if ! "$BUILD/${name}_fixed" fixed > "$LOGS/${name}_fixed_tsan.log" 2>&1; then
        die "修复版失败：TSan 告警或守恒断言没过，查 $LOGS/${name}_fixed_tsan.log"
    fi
    [ "$(grep -c 'WARNING: ThreadSanitizer' "$LOGS/${name}_fixed_tsan.log" || true)" -eq 0 ] \
        || die "修复版有 TSan 告警，查 $LOGS/${name}_fixed_tsan.log"
    grep -m1 '^\[fixed\]' "$LOGS/${name}_fixed_tsan.log"
    ok "修复版零告警，断言通过（坏版教材在 ${report}）"
}

# --- 实验 1：丢失更新（++counter） ---
do_race() { run_experiment counter_race.cpp race counter_race_bad_tsan.log; }

# --- 实验 2：check-then-act（余额窗口） ---
do_torn() { run_experiment check_then_act.cpp torn check_then_act_bad_tsan.log; }

# --- 实验 3：未同步惰性初始化（指针竞速） ---
do_lazy() { run_experiment lazy_init.cpp lazy lazy_init_bad_tsan.log; }

# --- 验收：三个修复版在 TSan 下连跑 10 轮，零告警 + 断言全过 ---
do_fixed() {
    prepare
    step "fixed" "验收轮：3 个修复版 × TSan × 连跑 10 次，任何一轮失败即打回"
    local pass=0
    for name in race torn lazy; do
        local src
        case "$name" in
            race) src=counter_race.cpp ;;
            torn) src=check_then_act.cpp ;;
            lazy) src=lazy_init.cpp ;;
        esac
        $CXX $CXXFLAGS $TSAN -O0 -g "$src" -o "$BUILD/${name}_fixed"
        local i=0
        while [ "$i" -lt 10 ]; do
            local round="$LOGS/${name}_fixed_round$((i + 1)).log"
            # 预期失败：轮次内一旦有竞态漏网，TSan 告警（异常退出）或断言失败都会进下面的 die
            if ! "$BUILD/${name}_fixed" fixed > "$round" 2>&1; then
                die "$name 第 $((i + 1)) 轮失败，日志在 $round"
            fi
            [ "$(grep -c 'WARNING: ThreadSanitizer' "$round" || true)" -eq 0 ] \
                || die "$name 第 $((i + 1)) 轮出现 TSan 告警，日志在 $round"
            i=$((i + 1))
        done
        pass=$((pass + 1))
        ok "${name}：10/10 轮零告警 + 守恒断言全过"
    done
    ok "验收通过 ${pass}/3 —— ./01_race_tsan.sh fixed 可随时复跑"
}

do_clean() {
    step "clean" "删除 build/ 与 logs/（跑一次 all 即可完整重建教材）"
    rm -rf "$BUILD" "$LOGS"
    ok "已清理"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        race)  do_race ;;
        torn)  do_torn ;;
        lazy)  do_lazy ;;
        fixed) do_fixed ;;
        clean) do_clean ;;
        all)   do_race; do_torn; do_lazy; do_fixed ;;
        *) echo "可用: race | torn | lazy | fixed | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
