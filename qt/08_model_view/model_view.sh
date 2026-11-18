#!/usr/bin/env bash
# =============================================================================
# 08 · Model/View 正统 —— 可搜索任务清单（QAbstractListModel + QSortFilterProxyModel）
# 用法: ./model_view.sh [apply|observe|clean|all]   (默认 all)
# 依赖: brew Qt 6（Widgets + Test 模块）、cmake
# 说明: all 不自动 clean —— build/ 与 logs/ 里的产物是本实验的教材
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

QT_PREFIX="$(brew --prefix qt)"
BUILD=build
LOGS=logs

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
note() { echo "  ⚠️  $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

prepare() {
    mkdir -p "$BUILD" "$LOGS"
}

do_apply() {
    step "apply" "CMake 配置 + 构建：任务模型与测试双目标"
    prepare
    {
        cmake -B "$BUILD" -S . -DCMAKE_PREFIX_PATH="$QT_PREFIX" -DCMAKE_BUILD_TYPE=Debug
        cmake --build "$BUILD"
    } 2>&1 | tee "$LOGS/build_output.txt"
    [[ -x "$BUILD/test_model" && -x "$BUILD/mv_demo" ]] || die "可执行文件未生成"
    ok "生成 $BUILD/test_model 与 $BUILD/mv_demo"
}

do_observe() {
    step "observe" "验收测试：万行过滤排序 / dataChanged 通知 / 插入性能对比（-O2 轮另跑）"
    prepare
    QT_QPA_PLATFORM=offscreen "$BUILD/test_model" 2>&1 | tee "$LOGS/test_output.txt"
    grep -q "Totals: .* passed, 0 failed" "$LOGS/test_output.txt" || die "测试未全过"

    step "observe-2" "demo 运行：过滤 → 排序 → 勾选 → 截图"
    QT_QPA_PLATFORM=offscreen "$BUILD/mv_demo" 2>&1 | tee "$LOGS/demo_output.txt"
    [[ -s "$LOGS/model_view.png" ]] || die "截图未生成"
    local dims
    dims="$(sips -g pixelWidth -g pixelHeight "$LOGS/model_view.png" 2>/dev/null | awk 'NR>1{printf "%s=%s ", $1, $2}')"
    ok "截图落盘 logs/model_view.png（${dims}）"
    note "人工目检：open logs/model_view.png —— 列表只剩任务 1 系列，首行带勾"
}

do_clean() {
    step "clean" "删除 build/ 与 logs/，目录回到实验前状态"
    rm -rf "$BUILD" "$LOGS"
    ok "已清理"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        apply)   do_apply ;;
        observe) do_observe ;;
        clean)   do_clean ;;
        all)     do_apply; do_observe ;;
        *) echo "可用: apply | observe | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
