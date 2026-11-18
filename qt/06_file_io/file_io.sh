#!/usr/bin/env bash
# =============================================================================
# 06 · 文件 IO 与持久化 —— 文本/二进制往返、QSettings、最近文件列表
# 用法: ./file_io.sh [apply|observe|clean|all]   (默认 all)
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
    step "apply" "CMake 配置 + 构建：IO 内核与验收测试双目标"
    prepare
    {
        cmake -B "$BUILD" -S . -DCMAKE_PREFIX_PATH="$QT_PREFIX" -DCMAKE_BUILD_TYPE=Debug
        cmake --build "$BUILD"
    } 2>&1 | tee "$LOGS/build_output.txt"
    [[ -x "$BUILD/test_file_io" && -x "$BUILD/file_io_demo" ]] || die "可执行文件未生成"
    ok "生成 $BUILD/test_file_io 与 $BUILD/file_io_demo"
}

do_observe() {
    step "observe" "验收测试：文本往返 / 二进制往返与版本 / QSettings 与最近文件"
    prepare
    QT_QPA_PLATFORM=offscreen "$BUILD/test_file_io" 2>&1 | tee "$LOGS/test_output.txt"
    grep -q "Totals: .* passed, 0 failed" "$LOGS/test_output.txt" || die "测试未全过"

    step "observe-2" "demo 运行：写中文文本 → 读回显示 → 二进制 → 最近文件 ini → 截图"
    QT_QPA_PLATFORM=offscreen "$BUILD/file_io_demo" 2>&1 | tee "$LOGS/demo_output.txt"
    [[ -s "$LOGS/file_io.png" ]] || die "截图未生成"
    local dims
    dims="$(sips -g pixelWidth -g pixelHeight "$LOGS/file_io.png" 2>/dev/null | awk 'NR>1{printf "%s=%s ", $1, $2}')"
    ok "截图落盘 logs/file_io.png（${dims}）"
    note "产物教材：logs/demo_note.txt（UTF-8 中文）/ demo_data.bin / 编辑框读回显示"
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
