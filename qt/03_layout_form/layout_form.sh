#!/usr/bin/env bash
# =============================================================================
# 03 · 布局系统与常用控件 —— 联系人表单（QFormLayout / validator / 状态联动）
# 用法: ./layout_form.sh [apply|observe|clean|all]   (默认 all)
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
    step "apply" "CMake 配置 + 构建：表单窗口与测试双目标"
    prepare
    {
        cmake -B "$BUILD" -S . -DCMAKE_PREFIX_PATH="$QT_PREFIX" -DCMAKE_BUILD_TYPE=Debug
        cmake --build "$BUILD"
    } 2>&1 | tee "$LOGS/build_output.txt"
    [[ -x "$BUILD/test_form" && -x "$BUILD/form_demo" ]] || die "可执行文件未生成"
    ok "生成 $BUILD/test_form 与 $BUILD/form_demo"
}

do_observe() {
    step "observe" "验收测试：validator 两态 / 必填联动 / spin-slider 镜像 / 双尺寸越界检查"
    prepare
    QT_QPA_PLATFORM=offscreen "$BUILD/test_form" 2>&1 | tee "$LOGS/test_output.txt"
    grep -q "Totals: .* passed, 0 failed" "$LOGS/test_output.txt" || die "测试未全过"

    step "observe-2" "demo 运行：填表 → 点击提交 → 放大窗口 → 截图目检"
    QT_QPA_PLATFORM=offscreen "$BUILD/form_demo" 2>&1 | tee "$LOGS/demo_output.txt"
    [[ -s "$LOGS/layout_form.png" ]] || die "截图未生成"
    local dims
    dims="$(sips -g pixelWidth -g pixelHeight "$LOGS/layout_form.png" 2>/dev/null | awk 'NR>1{printf "%s=%s ", $1, $2}')"
    ok "截图落盘 logs/layout_form.png（${dims}）"
    note "人工目检：open logs/layout_form.png —— 800x600 下表单自动拉伸铺满"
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
