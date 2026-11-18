#!/usr/bin/env bash
# =============================================================================
# 04 · 空指针与 NULL 偏移 —— 用 si_addr 的"小地址"特征给崩溃定性
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（容器内 gcc 13.3 / gdb 15.1）
# 说明: 三个现场 —— 直接 NULL(0x0) / NULL+偏移4(成员 mp) / NULL+偏移16(成员 score)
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
    gcc -g -O0 -Wall -Wextra -o build/deref_null deref_null.c
    gcc -g -O0 -Wall -Wextra -o build/null_member null_member.c
}

do_crash() {
    build_all
    step "crash" "三个现场：直接 NULL / NULL+4 / NULL+16，各自真实崩出 core"
    ulimit -c unlimited
    mkdir -p cores && rm -rf cores/*
    local rc=0
    mkdir -p cores/direct && (cd cores/direct && ../../build/deref_null) || rc=$?
    [ "$rc" -eq 139 ] || die "deref_null 期望 139，实际 $rc"
    [ -s cores/direct/core ] || die "direct 的 core 没落盘"
    ok "direct：exit 139，core 落盘（崩溃地址预期 0x0）"

    rc=0; mkdir -p cores/member4 && (cd cores/member4 && ../../build/null_member 4) || rc=$?
    [ "$rc" -eq 139 ] || die "null_member 4 期望 139，实际 $rc"
    [ -s cores/member4/core ] || die "member4 的 core 没落盘"
    ok "member4：exit 139，core 落盘（崩溃地址预期 0x4）"

    rc=0; mkdir -p cores/member16 && (cd cores/member16 && ../../build/null_member 16) || rc=$?
    [ "$rc" -eq 139 ] || die "null_member 16 期望 139，实际 $rc"
    [ -s cores/member16/core ] || die "member16 的 core 没落盘"
    ok "member16：exit 139，core 落盘（崩溃地址预期 0x10）"
}

si_addr_of() {  # si_addr_of <二进制> <core目录> —— 从 core 直读故障地址
    gdb -q -batch \
        -ex 'print $_siginfo.si_signo' \
        -ex 'print $_siginfo.si_code' \
        -ex 'print $_siginfo._sifields._sigfault.si_addr' \
        "$1" "$2/core" | awk '/^\$/{print $NF}' | tail -n 1
}

assert_addr() {  # assert_addr <实际> <预期> <现场名>
    [ "$1" = "$2" ] || die "$3：si_addr 期望 $2，实际 $1"
}

do_analyze() {
    build_all
    step "analyze" "三案并排定性：si_addr 都是小地址 —— NULL 家族的指纹"
    mkdir -p "$LOGS"
    local a4 a16 a0 bt4 bt16

    a0=$(si_addr_of build/deref_null  cores/direct)
    assert_addr "$a0" "0x0" "direct"
    ok "direct：si_signo=11，si_addr=$a0 —— NULL 直接解引用"

    bt4=$(gdb -q -batch -ex bt build/null_member cores/member4/core | awk '/#0/{print $NF; exit}')
    a4=$(si_addr_of build/null_member cores/member4)
    assert_addr "$a4" "0x4" "member4"
    ok "member4：si_addr=$a4（#$bt4）= NULL + offsetof(player,mp)"

    bt16=$(gdb -q -batch -ex bt build/null_member cores/member16/core | awk '/#0/{print $NF; exit}')
    a16=$(si_addr_of build/null_member cores/member16)
    assert_addr "$a16" "0x10" "member16"
    ok "member16：si_addr=$a16（#$bt16）= NULL + offsetof(player,score)"

    step "verdict" "定性方法论：故障地址 < 一页(4096) ⇒ 基址大概率是 NULL"
    {
        echo "direct    si_addr=$a0  → NULL + 0   （直接解引用）"
        echo "member4   si_addr=$a4  → NULL + 4   （offsetof player.mp）"
        echo "member16  si_addr=$a16 → NULL + 16  （offsetof player.score）"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "三案共用同一指纹：小地址故障 = NULL 基址 + 结构体偏移"
    note "反推工具：gdb 里 ptype struct player 看布局，p &((struct player*)0)->score 验证偏移"
}

do_clean() {
    step "clean" "删除产物 —— 容器与宿主机不留实验残留"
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
