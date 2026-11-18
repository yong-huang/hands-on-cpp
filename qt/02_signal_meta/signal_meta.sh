#!/usr/bin/env bash
# =============================================================================
# 02 · 信号槽与元对象系统 —— 温度换算器（QSignalSpy / invokeMethod / disconnect）
# 用法: ./signal_meta.sh [apply|observe|errors|clean|all]   (默认 all)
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
    step "apply" "CMake 配置 + 构建：AUTOMOC 处理 temperature.h 的 Q_OBJECT，Test 模块链接"
    mkdir -p "$BUILD" "$LOGS"
    {
        cmake -B "$BUILD" -S . -DCMAKE_PREFIX_PATH="$QT_PREFIX" -DCMAKE_BUILD_TYPE=Debug
        cmake --build "$BUILD"
    } 2>&1 | tee "$LOGS/build_output.txt"
    [[ -x "$BUILD/test_temperature" && -x "$BUILD/signal_meta_demo" ]] || die "可执行文件未生成"
    ok "生成 $BUILD/test_temperature 与 $BUILD/signal_meta_demo"
}

do_observe() {
    step "observe" "验收测试：QSignalSpy 捕获 / invokeMethod 按名调用 / disconnect 三条断言"
    mkdir -p "$LOGS"
    QT_QPA_PLATFORM=offscreen "$BUILD/test_temperature" 2>&1 | tee "$LOGS/test_output.txt"
    grep -q "Totals: .* passed, 0 failed" "$LOGS/test_output.txt" || die "测试未全过"

    step "observe-2" "demo 运行：函数指针与 lambda 两种 connect 驱动换算器，截图目检"
    QT_QPA_PLATFORM=offscreen "$BUILD/signal_meta_demo" 2>&1 | tee "$LOGS/demo_output.txt"
    [[ -s "$LOGS/signal_meta.png" ]] || die "截图未生成"
    local dims
    dims="$(sips -g pixelWidth -g pixelHeight "$LOGS/signal_meta.png" 2>/dev/null | awk 'NR>1{printf "%s=%s ", $1, $2}')"
    ok "截图落盘 logs/signal_meta.png（${dims}）"
    note "人工目检：open logs/signal_meta.png —— 应看到输入框 25 / 按钮 / 标签 77 °F"
}

do_errors() {
    step "errors" "复现第一大坑：删掉 temperature.h 里的 Q_OBJECT 宏再构建"
    prepare
    rm -rf build-broken build-broken-src
    mkdir -p build-broken-src
    sed 's/^    Q_OBJECT$//' temperature.h > build-broken-src/temperature.h
    cp main.cpp test_temperature.cpp CMakeLists.txt build-broken-src/
    cmake -B build-broken -S build-broken-src -DCMAKE_PREFIX_PATH="$QT_PREFIX" >/dev/null 2>&1

    set +e  # 这一步编译"预期失败"
    cmake --build build-broken > "$LOGS/no_qobject.txt" 2>&1
    local rc=$?
    set -e

    [[ $rc -ne 0 ]] || die "预期编译失败，却构建成功了 —— 检查 sed 是否真的删掉了 Q_OBJECT"
    grep -q "No Q_OBJECT in the class with the signal" "$LOGS/no_qobject.txt" \
        || die "报错里没有 static_assert 关键句"
    ok "编译失败如期发生（退出码 $rc ≠ 0），报错落盘 logs/no_qobject.txt"
    note "关键行：static_assert ... No Q_OBJECT in the class with the signal ——"
    note " 新手以为要靠 moc 才能发现，实际编译期就拦截（connect 的静态检查需要 Q_OBJECT 元信息）"

    rm -rf build-broken build-broken-src
}

do_clean() {
    step "clean" "删除 build/ 与 logs/，目录回到实验前状态"
    rm -rf "$BUILD" build-broken build-broken-src "$LOGS"
    ok "已清理"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        apply)   do_apply ;;
        observe) do_observe ;;
        errors)  do_errors ;;
        clean)   do_clean ;;
        all)     do_apply; do_observe; do_errors ;;
        *) echo "可用: apply | observe | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
