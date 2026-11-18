#!/usr/bin/env bash
# =============================================================================
# 10 · QPainter 与自定义控件 —— 绘图板（双缓冲 / 像素断言 / undo / 保存）
# 用法: ./painter.sh [apply|observe|clean|all]   (默认 all)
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
    step "apply" "CMake 配置 + 构建：画布与像素断言测试"
    prepare
    {
        cmake -B "$BUILD" -S . -DCMAKE_PREFIX_PATH="$QT_PREFIX" -DCMAKE_BUILD_TYPE=Debug
        cmake --build "$BUILD"
    } 2>&1 | tee "$LOGS/build_output.txt"
    [[ -x "$BUILD/test_canvas" && -x "$BUILD/painter_demo" ]] || die "可执行文件未生成"
    ok "生成 $BUILD/test_canvas 与 $BUILD/painter_demo"
}

do_observe() {
    step "observe" "验收测试：像素级画线 / 保存与 undo / resize 保留"
    prepare
    QT_QPA_PLATFORM=offscreen "$BUILD/test_canvas" 2>&1 | tee "$LOGS/test_output.txt"
    grep -q "Totals: .* passed, 0 failed" "$LOGS/test_output.txt" || die "测试未全过"

    step "observe-2" "demo 运行：画对角线 → 撤销竖线 → 保存 → 截图"
    QT_QPA_PLATFORM=offscreen "$BUILD/painter_demo" 2>&1 | tee "$LOGS/demo_output.txt"
    [[ -s "$LOGS/painter.png" ]] || die "截图未生成"
    local dims
    dims="$(sips -g pixelWidth -g pixelHeight "$LOGS/painter.png" 2>/dev/null | awk 'NR>1{printf "%s=%s ", $1, $2}')"
    ok "截图落盘 logs/painter.png（${dims}）"
    note "产物教材：logs/stroke.png（测试保存的笔画）/ doodle.png（demo 保存）；目检 painter.png"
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
