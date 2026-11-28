#!/usr/bin/env bash
# =============================================================================
# 19 · 死锁触发 abort —— 给"不崩的病"拍遗照：watchdog + AB-BA 死锁
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（gcc -pthread）
# 说明: T1 持 A 等 B / T2 持 B 等 A → 5 秒 watchdog abort → SIGABRT core；
#       bt 全景展示两线程互等的锁，mutex.__owner 指认持有人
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
    gcc -g -O0 -Wall -Wextra -pthread -o build/deadlock deadlock.c
}

do_crash() {
    build_all
    step "crash" "AB-BA 死锁 → 5 秒 watchdog abort → SIGABRT core"
    ulimit -c unlimited
    rm -rf cores/* && mkdir -p cores/dl
    local rc=0
    (cd cores/dl && ../../build/deadlock >dl.log 2>&1) || rc=$?
    [ "$rc" -eq 134 ] || die "deadlock 期望 134（SIGABRT），实际 $rc"
    [ -s cores/dl/core ] || die "dl 的 core 没落盘"
    ok "deadlock：exit 134，core 落盘"
    echo "  ---- 程序自述（死锁形成过程） ----"
    sed 's/^/  │ /' cores/dl/dl.log
}

do_analyze() {
    build_all
    step "allbt" "thread apply all bt：两线程互等的全景"
    mkdir -p "$LOGS"
    gdb -q -batch -ex 'thread apply all bt 7' \
        build/deadlock cores/dl/core | tee "$LOGS/allbt.txt" | sed -n '1,30p' | sed 's/^/  │ /'
    grep -qE "deadlock.c:(19|28)" "$LOGS/allbt.txt" || die "bt 里没有互等的两行（:19/:28）"
    grep -q "futex" "$LOGS/allbt.txt" || die "bt 里没有 futex 等待帧"
    ok "互等全景：T1 卡在 :19 等 B，T2 卡在 :28 等 A——等待环闭合"

    step "owner" "mutex.__owner 指认持有人：谁拿着 A、谁拿着 B"
    local ownA ownB
    ownA=$(gdb -q -batch -ex 'print ((pthread_mutex_t*)&A)->__data.__owner' \
        build/deadlock cores/dl/core | awk '/^\$/{print $NF}')
    ownB=$(gdb -q -batch -ex 'print ((pthread_mutex_t*)&B)->__data.__owner' \
        build/deadlock cores/dl/core | awk '/^\$/{print $NF}')
    gdb -q -batch -ex 'thread' build/deadlock cores/dl/core >>"$LOGS/owner.txt" 2>&1 || true
    echo "  │ A 的持有者 = LWP $ownA（T1），B 的持有者 = LWP $ownB（T2）—— 等待环闭合" | tee -a "$LOGS/owner.txt" | sed 's/^/  │ /'
    [ -n "$ownA" ] && [ -n "$ownB" ] || die "owner 字段没取到"
    note "对照：info threads 里 worker 的 LWP = 各自已持有锁的 owner 值"

    step "verdict" "死锁三步法与修复方向"
    {
        echo "1. 无 core 的死锁：watchdog 超时 abort 主动拍照（本案）或 jstack/gdb attach 现场抓"
        echo "2. thread apply all bt：两线程各卡在第二个 lock 上 → AB-BA 环状等待"
        echo "3. mutex.__owner 指认持有人 → 画出 等待环 → 加锁顺序统一 / trylock 超时 fallback"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "死锁三步法落盘 logs/verdict.txt"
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
