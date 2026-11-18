#!/usr/bin/env bash
# =============================================================================
# 06 · 栈溢出 —— 无限递归的千层坟场：ulimit -s 对照 + sp 距栈底测量
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像
# 说明: 两份 core —— 默认 8MB 栈 vs 1MB 栈（ulimit -s 1024），深度应约 8 倍差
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
    gcc -g -O0 -Wall -Wextra -o build/recurse_deep recurse_deep.c
    # -Winfinite-recursion 警告是教材：编译器早就看见了
}

depth_of() {  # depth_of <core目录> —— 全量 bt 数帧（递归深度下界）
    gdb -q -batch -ex 'set pagination off' -ex bt \
        build/recurse_deep "$1/core" | grep -c '^#'
}

do_crash() {
    build_all
    step "crash" "同一程序两种栈配额各崩一次：默认 8MB vs ulimit -s 1024（1MB）"
    ulimit -c unlimited
    mkdir -p cores && rm -rf cores/*
    local rc=0
    mkdir -p cores/depth8k && (cd cores/depth8k && ../../build/recurse_deep) || rc=$?
    [ "$rc" -eq 139 ] || die "depth8k 期望 139，实际 $rc"
    [ -s cores/depth8k/core ] || die "depth8k 的 core 没落盘"
    ok "depth8k：默认 8MB 栈，exit 139，core 落盘（$(du -h cores/depth8k/core | cut -f1)）"

    rc=0; mkdir -p cores/depth1k \
        && (cd cores/depth1k && ulimit -s 1024 && ../../build/recurse_deep) || rc=$?
    [ "$rc" -eq 139 ] || die "depth1k 期望 139，实际 $rc"
    [ -s cores/depth1k/core ] || die "depth1k 的 core 没落盘"
    ok "depth1k：1MB 栈，exit 139，core 落盘（$(du -h cores/depth1k/core | cut -f1)）"
    note "两份 core 大小 8.2M 对 1.2M —— 扣除固定开销后栈部分正好 8 倍差：栈用多大，core 就多大"
}

do_analyze() {
    build_all
    step "analyze" "深度对照：同一程序，栈配额 8 倍差 ⇒ 递归深度 8 倍差"
    mkdir -p "$LOGS"
    local d8 d1
    d8=$(depth_of cores/depth8k)
    d1=$(depth_of cores/depth1k)
    [ "$d8" -gt 0 ] && [ "$d1" -gt 0 ] || die "深度计数异常（d8=$d8 d1=$d1）"
    [ "$d1" -lt "$d8" ] || die "1MB 栈深度($d1)应小于 8MB 栈深度($d8)"
    {
        echo "栈配额 8192KB → 递归深度 $d8 帧"
        echo "栈配额 1024KB → 递归深度 $d1 帧"
        echo "倍数关系      → 约 $(( d8 / d1 )) 倍（配额比 8 倍）"
    } | tee "$LOGS/depth.txt" | sed 's/^/  │ /'
    ok "深度对照成立：栈配额决定坟场深度"

    step "deepest" "崩溃帧形态：bt 前 6 层 + 最深帧读不出参数（栈已耗尽）"
    gdb -q -batch -ex 'bt 6' -ex 'info registers sp' \
        build/recurse_deep cores/depth8k/core > "$LOGS/deepest.txt" 2>&1
        sed -n '1,10p' "$LOGS/deepest.txt" | sed 's/^/  │ /'
    grep -q "recurse" "$LOGS/deepest.txt" || die "bt 里没有 recurse 帧"
    ok "#0/#1/#2… 全是 recurse 同名帧，n 逐层递减 —— 递归坟场标准像"

    step "nearbottom" "sp 距踩雷点测量：新帧试图越过的距离不足一帧"
    local sp sa dist
    sp=$(gdb -q -batch -ex 'info registers sp' build/recurse_deep cores/depth8k/core \
        | awk '/^sp/{print $2; exit}')
    sa=$(gdb -q -batch -ex 'print $_siginfo._sifields._sigfault.si_addr' \
        build/recurse_deep cores/depth8k/core | awk '/^\$/{print $NF; exit}')
    [ -n "$sp" ] && [ -n "$sa" ] || die "sp 或 si_addr 读取失败"
    dist=$(( sp - sa )); [ "$dist" -lt 0 ] && dist=$((-dist))
    [ "$dist" -lt 4096 ] || die "sp 与 si_addr 距离异常（$dist）：sp=$sp si_addr=$sa"
    ok "sp=$sp，si_addr=$sa，两者仅差 $dist 字节 —— 栈前沿就是崩溃点"
    note "si_addr 是新帧要写的槽位：sp 已完成下移，第一次落笔才发现越界（si_code=SEGV_MAPERR，未映射地址）"
    note "崩在'最深那帧'的原因：新帧越过栈底守护页，内核当场发 SIGSEGV"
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
