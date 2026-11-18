#!/usr/bin/env bash
# =============================================================================
# 01 · 构建体系与第一个窗口 —— CMake 配置 / offscreen 运行与截图 / 链接错误复现
# 用法: ./build_first_window.sh [apply|observe|errors|clean|all]   (默认 all)
# 依赖: brew Qt 6（brew install qt）、cmake（brew install cmake）
# 说明: all 不自动 clean —— build/ 与 logs/ 里的产物是本实验的教材，
#       看完再手动执行 ./build_first_window.sh clean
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
    step "apply" "CMake 配置 + 构建：find_package(Qt6) 靠 CMAKE_PREFIX_PATH 找到 keg-only 的 brew Qt"
    prepare
    {
        cmake -B "$BUILD" -S . -DCMAKE_PREFIX_PATH="$QT_PREFIX" -DCMAKE_BUILD_TYPE=Debug
        cmake --build "$BUILD"
    } 2>&1 | tee "$LOGS/build_output.txt"
    [[ -x "$BUILD/first_window" ]] || die "可执行文件未生成"
    ok "生成 $BUILD/first_window（完整输出落盘 logs/build_output.txt）"
}

do_observe() {
    step "observe" "offscreen 无头运行：程序化点击改标题 → grab 截图 → 断言，失败即非零退出"
    prepare
    QT_QPA_PLATFORM=offscreen "$BUILD/first_window" 2>&1 | tee "$LOGS/run_output.txt"
    [[ -s "$LOGS/first_window.png" ]] || die "截图未生成"
    local dims
    dims="$(sips -g pixelWidth -g pixelHeight "$LOGS/first_window.png" 2>/dev/null | awk 'NR>1{printf "%s=%s ", $1, $2}')"
    ok "截图落盘 logs/first_window.png（${dims}）"
    note "人工目检：open logs/first_window.png —— 应看到窗口中央一枚按钮"
}

do_errors() {
    step "errors" "复现链接错误：把 Qt6::Widgets 链接行换成只保留 include 路径的版本（编译能过、链接爆）"
    prepare
    rm -rf build-broken build-broken-src   # 幂等：上次运行的残留先清掉
    mkdir -p build-broken-src
    # 只摘走链接职责、保留头文件路径 —— 若连 include 一起摘，编译期就报 file not found，到不了链接期
    sed 's|^target_link_libraries(first_window PRIVATE Qt6::Widgets)|target_include_directories(first_window PRIVATE ${Qt6Widgets_INCLUDE_DIRS})|' \
        CMakeLists.txt > build-broken-src/CMakeLists.txt
    cp main.cpp build-broken-src/
    cmake -B build-broken -S build-broken-src -DCMAKE_PREFIX_PATH="$QT_PREFIX" >/dev/null 2>&1

    set +e  # 这一步构建"预期失败"，不能让 set -e 把整个脚本带崩
    cmake --build build-broken > "$LOGS/link_error.txt" 2>&1
    local rc=$?
    set -e

    [[ $rc -ne 0 ]] || die "预期链接失败，却构建成功了 —— 检查 sed 是否真的注释掉了链接行"
    grep -q "Undefined symbols" "$LOGS/link_error.txt" || die "报错里没有 Undefined symbols 段"
    grep -q "QApplication" "$LOGS/link_error.txt" || die "报错里没有 QApplication 符号"
    ok "链接失败如期发生（退出码 $rc ≠ 0），报错原文落盘 logs/link_error.txt"
    note "报错关键行：$(grep -m1 'Undefined symbols' "$LOGS/link_error.txt")"
    note " QApplication 的定义体在 Qt6Widgets 带进来的框架里 —— 欠条无人兑现，与符号表实验（core/01）同机理"

    rm -rf build-broken build-broken-src
}

do_clean() {
    step "clean" "删除 build/ build-broken/ build-broken-src/ logs/，目录回到实验前状态"
    rm -rf "$BUILD" build-broken build-broken-src "$LOGS" CMakeLists.broken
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
        *) echo "可用: apply | observe | errors | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
