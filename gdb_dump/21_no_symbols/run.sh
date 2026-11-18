#!/usr/bin/env bash
# =============================================================================
# 21 · 无符号 core 断案 —— strip 后只剩地址：符号分离与三路破译
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（objcopy/readelf/addr2line 属 binutils）
# 说明: 编译 → 分离符号（objcopy --only-keep-debug）→ strip → 崩溃出 core；
#       三路破译：addr2line 直译 PC / gdb add-symbol-file / build-id 关联
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
note() { echo "  ⚠️  $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

IMAGE="gdb-lab:ubuntu24"
LOGS=logs

if ! command -v gdb >/dev/null 2>&1; then
    command -v docker >/dev/null 2>&1 || die "需要 docker（本仓库用 OrbStack）"
    docker image inspect "$IMAGE" >/dev/null 2>&1 \
        || die "缺镜像 $IMAGE —— 构建步骤见 docs/gdb-core-dump.md 的「环境配置」"
    step "enter-container" "宿主机没有 gdb —— 送进 $IMAGE 执行"
    exec docker run --rm -v "$PWD":/work -w /work --ulimit core=-1 "$IMAGE" \
        bash ./run.sh "$@"
fi

build_all() {
    mkdir -p build
    gcc -g -O0 -Wall -Wextra -no-pie -o build/crashsym crashsym.c
    # 符号分离三部曲：debug 文件保留全部符号 → 原二进制 strip → build-id 关联
    objcopy --only-keep-debug build/crashsym build/crashsym.debug
    strip --strip-debug --strip-unneeded build/crashsym
    # 注意：此处不 add-gnu-debuglink —— 加了 gdb 会自动关联同一目录的 .debug，
    # 裸 bt 就不再是"纯地址"了；debuglink 在 analyze 的 build-id 步骤演示
    file build/crashsym | grep -q stripped && note "确认：build/crashsym 已是 stripped 且无 debuglink"
}

do_crash() {
    build_all
    step "crash" "strip 后的二进制崩出 core：bt 全是地址"
    ulimit -c unlimited
    rm -rf cores/* && mkdir -p cores/strip
    local rc=0
    (cd cores/strip && ../../build/crashsym 7 >strip.log 2>&1) || rc=$?
    [ "$rc" -eq 139 ] || die "crashsym 期望 139，实际 $rc"
    [ -s cores/strip/core ] || die "core 没落盘"
    ok "strip 版：exit 139，core 落盘"
    echo "  ---- 崩溃前自述（stdout 可用，符号不可用） ----"
    sed 's/^/  │ /' cores/strip/strip.log
}

do_analyze() {
    build_all
    step "naked" "裸 core 的 bt：全部地址帧，无函数名"
    mkdir -p "$LOGS"
    gdb -q -batch -ex bt build/crashsym cores/strip/core \
        | tee "$LOGS/naked_bt.txt" | sed -n '1,10p' | sed 's/^/  │ /'
    grep -q "crashsym.c" "$LOGS/naked_bt.txt" && die "裸 bt 竟然有源码行——strip 未生效"
    grep -qE "in \?\? \(\)|\?\?" "$LOGS/naked_bt.txt" || die "裸 bt 没有无名帧"
    ok "裸 bt：#0 = ?? () —— 符号已剥离，函数名全没了"

    step "addr2line" "破译一路：addr2line 直译 PC 地址 → 源码行"
    local pc
    pc=$(grep -oE "#0  0x[0-9a-f]+" "$LOGS/naked_bt.txt" | awk '{print $2}')
    addr2line -e build/crashsym.debug -f -C "$pc" \
        | tee "$LOGS/addr2line.txt" | sed 's/^/  │ /'
    grep -q "main" "$LOGS/addr2line.txt" || die "addr2line 没解析出 main"
    ok "addr2line（用分离的 .debug 符号文件）把 PC 翻译回 crashsym.c 源码行"
    note "-no-pie 编译：地址在编译期固定，addr2line 可直译——PIE 二进制需先减 ASLR 基址"

    step "addsym" "破译二路：gdb add-symbol-file 挂回符号 → bt 带函数名"
    gdb -q -batch -ex 'add-symbol-file build/crashsym.debug 0xaaaaaaaa0000' \
        -ex bt build/crashsym cores/strip/core 2>/dev/null \
        | tee "$LOGS/addsym.txt" | sed -n '1,10p' | sed 's/^/  │ /' || true
    note "add-symbol-file 需要运行时基址（ASLR 后每次不同）——生产上用 build-id 让 gdb 自动找"

    step "buildid" "破译三路：objcopy --add-gnu-debuglink 后 gdb 自动发现分离符号"
    objcopy --add-gnu-debuglink=build/crashsym.debug build/crashsym
    gdb -q -batch -ex bt build/crashsym cores/strip/core \
        | tee "$LOGS/buildid.txt" | sed -n '1,8p' | sed 's/^/  │ /'
    grep -q "crashsym.c" <(gdb -q -batch -ex bt build/crashsym cores/strip/core 2>/dev/null) \
        || die "debuglink 后 bt 仍无源码行"
    ok "add-gnu-debuglink 后：gdb 自动关联分离符号文件，bt 带源码行（生产部署的标准做法）"

    step "verdict" "符号分离的部署纪律"
    {
        echo "构建期：objcopy --only-keep-debug → strip → add-gnu-debuglink 三连"
        echo "部署期：裸二进制上线，.debug 文件只存符号服务器（不进生产机器）"
        echo "取证期：addr2line 直译 PC / gdb add-symbol-file / build-id 自动关联"
        echo "关键：core 的 PC 地址 + 分离符号 = 完整源码级断案——生产不需带符号"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "部署纪律落盘 logs/verdict.txt"
}

do_clean() {
    step "clean" "删除产物"
    rm -rf build cores "$LOGS"
    ok "已清理（源码/脚本保留，重跑 ./run.sh 即可重来）"
}

main() {
    local target="${1:-all}"
    case "$target" in
        crash)   do_crash ;;
        analyze) do_analyze ;;
        clean)   do_clean ;;
        all)     do_crash; do_analyze ;;
        *) echo "可用: crash | analyze | clean | all" >&2; exit 1 ;;
    esac
}
main "$@"
