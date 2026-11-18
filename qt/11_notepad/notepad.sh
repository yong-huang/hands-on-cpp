#!/usr/bin/env bash
# =============================================================================
# 11 · 🏁 终极串联 —— 完整记事本 Notepad Pro（文件全流程/查找/设置/最近文件）
# 用法: ./notepad.sh [apply|observe|clean|all]   (默认 all)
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
    step "apply" "CMake 配置 + 构建：记事本与场景测试"
    prepare
    {
        cmake -B "$BUILD" -S . -DCMAKE_PREFIX_PATH="$QT_PREFIX" -DCMAKE_BUILD_TYPE=Debug
        cmake --build "$BUILD"
    } 2>&1 | tee "$LOGS/build_output.txt"
    [[ -x "$BUILD/test_notepad" && -x "$BUILD/notepad_demo" ]] || die "可执行文件未生成"
    ok "生成 $BUILD/test_notepad 与 $BUILD/notepad_demo"
}

do_observe() {
    step "observe" "验收测试：场景往返 / 关闭三选一 / 设置与最近文件恢复"
    prepare
    QT_QPA_PLATFORM=offscreen "$BUILD/test_notepad" 2>&1 | tee "$LOGS/test_output.txt"
    grep -q "Totals: .* passed, 0 failed" "$LOGS/test_output.txt" || die "测试未全过"

    step "observe-2" "demo 运行：输入→另存→查找→关闭拦截→保存退出→截图"
    QT_QPA_PLATFORM=offscreen "$BUILD/notepad_demo" 2>&1 | tee "$LOGS/demo_output.txt"
    [[ -s "$LOGS/notepad.png" ]] || die "截图未生成"
    local dims
    dims="$(sips -g pixelWidth -g pixelHeight "$LOGS/notepad.png" 2>/dev/null | awk 'NR>1{printf "%s=%s ", $1, $2}')"
    ok "截图落盘 logs/notepad.png（${dims}）"
    note "人工目检：open logs/notepad.png —— 标题含 note.txt、状态栏已找到、菜单最近打开 1 条"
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
