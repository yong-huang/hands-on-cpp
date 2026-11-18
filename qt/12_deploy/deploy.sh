#!/usr/bin/env bash
# =============================================================================
# 12 · 🏄 出厂发布 —— Release 构建 → macdeployqt → bundle 三条断言
# 用法: ./deploy.sh [apply|deploy|check|clean|all]   (默认 all)
#   apply  Release 构建出 NotepadPro.app（此时仍依赖 brew 路径）
#   deploy macdeployqt 拷贝框架进 bundle 并修 rpath
#   check  ./check_bundle.sh 三条断言（零 homebrew 引用 / 自含 / 启动退出码 0）
# 说明: all 不自动 clean —— build/ 与 logs/ 里的产物是本实验的教材
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

QT_PREFIX="$(brew --prefix qt)"
MACDEPLOYQT="$QT_PREFIX/bin/macdeployqt"
BUILD=build
LOGS=logs
APP="$BUILD/NotepadPro.app"

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
note() { echo "  ⚠️  $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

prepare() {
    mkdir -p "$BUILD" "$LOGS"
}

do_apply() {
    step "apply" "Release 构建：MACOSX_BUNDLE 出 NotepadPro.app（此时仍链接 brew 路径）"
    prepare
    {
        cmake -B "$BUILD" -S . -DCMAKE_PREFIX_PATH="$QT_PREFIX" -DCMAKE_BUILD_TYPE=Release
        cmake --build "$BUILD"
    } 2>&1 | tee "$LOGS/build_output.txt"
    [[ -x "$APP/Contents/MacOS/NotepadPro" ]] || die "bundle 未生成"
    ok "生成 ${APP}（未部署态）"
    otool -L "$APP/Contents/MacOS/NotepadPro" | grep -c "/opt/homebrew" > "$LOGS/brew_refs_before.txt" || true
    ok "部署前 brew 引用数：$(cat "$LOGS/brew_refs_before.txt")（落盘 logs/brew_refs_before.txt）"
}

do_deploy() {
    step "deploy" "macdeployqt：拷贝 Qt 框架进 bundle + 修 rpath"
    prepare
    [[ -x "$MACDEPLOYQT" ]] || die "macdeployqt 不存在：$MACDEPLOYQT"
    {
        "$MACDEPLOYQT" "$APP" -verbose=1
    } 2>&1 | tee "$LOGS/deploy_output.txt"
    [[ -d "$APP/Contents/Frameworks" ]] || die "Frameworks 目录未生成"
    ok "框架已拷入 $APP/Contents/Frameworks/（部署日志落盘 logs/deploy_output.txt）"
}

do_check() {
    step "check" "三条断言：零 homebrew 引用 / Frameworks 自含 / offscreen 启动退出码 0"
    prepare
    ./check_bundle.sh "$APP" 2>&1 | tee "$LOGS/check_output.txt"
    grep -q "三条验收全过" "$LOGS/check_output.txt" || die "bundle 检查未全过"
}

do_clean() {
    step "clean" "删除 build/ 与 logs/，目录回到实验前状态"
    rm -rf "$BUILD" "$LOGS"
    ok "已清理"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        apply)  do_apply ;;
        deploy) do_deploy ;;
        check)  do_check ;;
        clean)  do_clean ;;
        all)    do_apply; do_deploy; do_check ;;
        *) echo "可用: apply | deploy | check | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
