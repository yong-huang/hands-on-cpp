#!/usr/bin/env bash
# =============================================================================
# 05 · 对话框全家桶与自定义 QDialog —— 查找双路径 / 颜色编程化 / 非模态
# 用法: ./dialogs.sh [apply|observe|clean|all]   (默认 all)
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
    step "apply" "CMake 配置 + 构建：查找对话框 / 主窗口 / 测试三目标"
    prepare
    {
        cmake -B "$BUILD" -S . -DCMAKE_PREFIX_PATH="$QT_PREFIX" -DCMAKE_BUILD_TYPE=Debug
        cmake --build "$BUILD"
    } 2>&1 | tee "$LOGS/build_output.txt"
    [[ -x "$BUILD/test_dialogs" && -x "$BUILD/dialogs_demo" ]] || die "可执行文件未生成"
    ok "生成 $BUILD/test_dialogs 与 $BUILD/dialogs_demo"
}

do_observe() {
    step "observe" "验收测试：查找双路径 / 信号参数 / 颜色编程化 / 非模态响应"
    prepare
    QT_QPA_PLATFORM=offscreen "$BUILD/test_dialogs" 2>&1 | tee "$LOGS/test_output.txt"
    grep -q "Totals: .* passed, 0 failed" "$LOGS/test_output.txt" || die "测试未全过"

    step "observe-2" "demo 运行：非模态查找 → 命中高亮 → 颜色对话框实例化路径 → 截图"
    QT_QPA_PLATFORM=offscreen "$BUILD/dialogs_demo" 2>&1 | tee "$LOGS/demo_output.txt"
    [[ -s "$LOGS/dialogs.png" ]] || die "截图未生成"
    local dims
    dims="$(sips -g pixelWidth -g pixelHeight "$LOGS/dialogs.png" 2>/dev/null | awk 'NR>1{printf "%s=%s ", $1, $2}')"
    ok "截图落盘 logs/dialogs.png（${dims}）"
    note "人工目检：open logs/dialogs.png —— 正文里 needle 应处于选中高亮态"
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
