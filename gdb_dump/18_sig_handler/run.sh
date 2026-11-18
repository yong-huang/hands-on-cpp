#!/usr/bin/env bash
# =============================================================================
# 18 · 信号处理函数内崩溃 —— bt 里的〈signal handler called〉嵌套帧
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像
# 说明: SIGUSR1 的 handler 里先调 printf（unsafe）再解引用 NULL —— 崩溃时
#       bt 呈现"main → handler 入口帧 → handler 崩点"的双层 signal 帧结构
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
    gcc -g -O0 -Wall -Wextra -o build/sig_handler sig_handler.c
}

# 后台起进程，向它发 SIGUSR1，等它崩
do_crash() {
    build_all
    step "crash" "kill -USR1 触发 handler → handler 内解引用 NULL → 双层 signal 帧"
    ulimit -c unlimited
    rm -rf cores/* && mkdir -p cores/sig
    cd cores/sig
    ../../build/sig_handler >sig.log 2>&1 &
    local pid=$!
    sleep 1
    kill -USR1 "$pid" || true
    local rc=0
    wait "$pid" || rc=$?
    cd ../..
    [ "$rc" -eq 139 ] || die "sig_handler 期望 139，实际 $rc"
    [ -s cores/sig/core ] || die "sig 的 core 没落盘"
    ok "sig：exit 139，core 落盘（handler 内二次崩溃）"
    echo "  ---- 崩溃前的自述 ----"
    sed 's/^/  │ /' cores/sig/sig.log
}

do_analyze() {
    build_all
    step "frames" "bt 全景：〈signal handler called〉双层帧结构"
    mkdir -p "$LOGS"
    gdb -q -batch -ex 'bt 6' \
        build/sig_handler cores/sig/core | tee "$LOGS/bt.txt" | sed -n '1,14p' | sed 's/^/  │ /'
    grep -q "signal handler called" "$LOGS/bt.txt" || die "bt 里没有 signal handler 帧"
    grep -q "bad_handler" "$LOGS/bt.txt" || die "bt 里没有 bad_handler"
    ok "双层帧确认：主栈帧 → 〈signal handler called〉→ handler 崩点"

    step "unsafe" "async-signal-safe 违规指认：handler 里的 printf"
    grep -E "printf|handler" "$LOGS/bt.txt" | head -4 | sed 's/^/  │ /'
    ok "handler 调用 printf —— async-signal-safe 白名单之外的典型违规"
    note "printf 持有 stdio 内部锁：若信号打断的正是另一线程的 printf，重入即死锁（本项目单线程版表现为崩溃）"

    step "verdict" "handler 编写规则与本案教训"
    {
        echo "async-signal-safe 白名单外的一切（printf/malloc/锁）都可能在 handler 里引爆"
        echo "本案崩点在 handler 内的第二处危险动作（NULL 解引用）——bt 展示完整嵌套"
        echo "正确姿势：handler 只写 volatile sig_atomic_t 标志，工作交回主循环"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "教训落盘 logs/verdict.txt"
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
