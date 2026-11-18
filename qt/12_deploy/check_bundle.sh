#!/usr/bin/env bash
# check_bundle.sh —— 打包验收三条断言（供 deploy.sh 调用，也可单独跑）
# 用法: ./check_bundle.sh <app-bundle 路径>   例: ./check_bundle.sh build/NotepadPro.app
set -euo pipefail
cd "$(dirname "$0")"

APP="${1:-build/NotepadPro.app}"
BIN="$APP/Contents/MacOS/NotepadPro"
step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

[[ -d "$APP" ]] || die "bundle 不存在: $APP"
[[ -x "$BIN" ]] || die "主二进制不存在: $BIN"

step "check-1" "otool -L 主二进制：零 /opt/homebrew 引用（全部指向 bundle 内 @executable_path）"
otool -l "$BIN" >/dev/null   # 二进制可解析
DEPS="$(otool -L "$BIN")"
echo "$DEPS" | grep -q "/opt/homebrew" && die "发现 homebrew 路径引用：$(echo "$DEPS" | grep '/opt/homebrew' | head -2)"
ok "otool -L 无 /opt/homebrew 引用"

step "check-2" "bundle 自含：Frameworks 目录有 Qt 框架，Info.plist 有可执行声明"
# Qt6 框架目录名不带版本数字：QtWidgets.framework / QtGui.framework / QtCore.framework
ls "$APP/Contents/Frameworks/" | grep -q "QtWidgets.framework" || die "Frameworks 缺 QtWidgets.framework"
ls "$APP/Contents/Frameworks/" | grep -q "QtGui.framework"     || die "Frameworks 缺 QtGui.framework"
ls "$APP/Contents/Frameworks/" | grep -q "QtCore.framework"    || die "Frameworks 缺 QtCore.framework"
plutil -extract CFBundleExecutable raw "$APP/Contents/Info.plist" >/dev/null 2>&1 \
    || die "Info.plist 缺 CFBundleExecutable"
ok "QtWidgets/QtGui/QtCore 框架在列，Info.plist 含 CFBundleExecutable"

step "check-3" "bundle 二进制原生启动（真实用户路径）：退出码 0"
# ⚠️ 不用 QT_QPA_PLATFORM=offscreen：macdeployqt 有意不部署 offscreen 开发插件，
# bundle 里只带 cocoa——发布物的启动验收走真实用户的原生路径
"$BIN" >/dev/null 2>&1 || die "bundle 二进制启动失败（退出码非 0）"
ok "原生（cocoa）启动退出码 0"

echo
echo "✅ 三条验收全过：bundle 自含、无 brew 依赖路径、可独立启动"
