#!/usr/bin/env bash
# =============================================================================
# 17 · 多线程崩溃定位 —— 崩溃的另有其人，主线程只是路过
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（gcc -pthread）
# 说明: 3 个 worker 中 2 号解引用 NULL；主线程停在 pthread_join。
#       core 记录全部线程快照（每个线程一份 NT_PRSTATUS）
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
    gcc -g -O0 -Wall -Wextra -pthread -o build/mt_crash mt_crash.c
}

do_crash() {
    build_all
    step "crash" "3 worker 中 2 号踩雷：SIGSEGV 定格全线程快照"
    ulimit -c unlimited
    rm -rf cores/* && mkdir -p cores/mt
    local rc=0
    (cd cores/mt && ../../build/mt_crash >mt.log 2>&1) || rc=$?
    [ "$rc" -eq 139 ] || die "mt_crash 期望 139，实际 $rc"
    [ -s cores/mt/core ] || die "mt 的 core 没落盘"
    ok "mt：exit 139，core 落盘（全线程快照）"
    echo "  ---- 崩溃前的自述 ----"
    tail -3 cores/mt/mt.log | sed 's/^/  │ /'
}

do_analyze() {
    build_all
    step "threads" "info threads：* 标记的就是肇事线程（其余线程的现场一并定格）"
    mkdir -p "$LOGS"
    gdb -q -batch -ex 'info threads' \
        build/mt_crash cores/mt/core | tee "$LOGS/threads.txt" | sed -n '1,18p' | sed 's/^/  │ /'
    grep -qE "^\*|Selected" "$LOGS/threads.txt" || grep -qE "\*" "$LOGS/threads.txt" || die "info threads 没有崩溃线程标记"
    ok "threads 清单落盘：崩溃线程带 * 标记（gdb 自动停在收到信号的线程）"

    step "crashthread" "肇事线程的 bt：定位 NULL 解引用行 + 主线程的 join 现场"
    gdb -q -batch -ex 'thread apply all bt 3' \
        build/mt_crash cores/mt/core | tee "$LOGS/allbt.txt" | sed -n '1,20p' | sed 's/^/  │ /'
    grep -qE "mt_crash.c:16" "$LOGS/allbt.txt" || die "bt 里没有 NULL 解引用行（:16）"
    grep -q "futex" "$LOGS/allbt.txt" || die "bt 里没有主线程的 join 等待现场（futex）"
    ok "两线程现场齐：肇事线程崩在 :16，主线程停在 pthread_join 内部的 futex 等待"

    step "prstatus" "NT_PRSTATUS 线程快照计数：core 是全进程快照的实证"
    local n
    n=$(readelf -lW cores/mt/core | grep -c LOAD)
    note "core 大小 $(du -h cores/mt/core | cut -f1)；每个线程一份 NT_PRSTATUS（readelf -n 计数见下）"
    n=$(readelf -nW cores/mt/core | grep -c "NT_PRSTATUS" || true)
    [ "$n" -ge 4 ] || die "NT_PRSTATUS 只有 $n 条（4 线程应 ≥4 条）"
    ok "NT_PRSTATUS × $n：4 线程（3 worker + main）各一份寄存器快照"

    step "verdict" "多线程断案三步法"
    {
        echo "1. info threads 认崩溃线程（* 标记 = gdb 自动停在收到信号的线程）"
        echo "2. thread apply all bt 存档全景——主线程停 join、其他 worker 停 usleep 都是清白的证据"
        echo "3. 崩溃线程的 bt 定位案发行；NT_PRSTATUS 计数 = 线程数（全进程快照的实证）"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "三步法落盘 logs/verdict.txt"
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
