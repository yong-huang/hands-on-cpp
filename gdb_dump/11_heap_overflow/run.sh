#!/usr/bin/env bash
# =============================================================================
# 11 · 堆溢出破坏元数据 —— 崩溃点在千里之外：从远处崩溃回溯真凶写点
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（glibc 2.39；valgrind 交叉印证）
# 说明: 案发行与崩溃点分离——memset 越界写坏相邻 chunk 头，
#       崩溃发生在之后的 free(b)（glibc 检测 chunk 元数据损坏）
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
    gcc -g -O0 -Wall -Wextra -o build/heap_overflow heap_overflow.c
}

do_crash() {
    build_all
    step "crash" "越界写 → 自述打印 → free(b) 引爆（SIGABRT 134）"
    ulimit -c unlimited
    rm -rf cores/* && mkdir -p cores/ovf
    local rc=0
    (cd cores/ovf && ../../build/heap_overflow >ovf_stderr.log 2>&1) || rc=$?
    [ "$rc" -eq 134 ] || die "heap_overflow 期望 134（SIGABRT），实际 $rc"
    [ -s cores/ovf/core ] || die "ovf 的 core 没落盘"
    ok "ovf：exit 134，core 落盘"
    grep -qE "free\(\)|corrupt|invalid|size" cores/ovf/ovf_stderr.log \
        || die "stderr 里没有 glibc 堆消息"
    ok "stderr 横幅：$(grep -oE '(free|malloc)\(\).*|corruption.*' cores/ovf/ovf_stderr.log | head -1)"
    echo "  ---- 程序自述与 glibc 消息（stderr 原文） ----"
    sed 's/^/  │ /' cores/ovf/ovf_stderr.log
}

do_analyze() {
    build_all
    step "analyze" "两层结论：崩溃点在 free(b)，案发行在 memset"
    mkdir -p "$LOGS"
    gdb -q -batch -ex 'bt 10' \
        build/heap_overflow cores/ovf/core | tee "$LOGS/bt.txt" > /dev/null; sed -n '1,14p' "$LOGS/bt.txt" | sed 's/^/  │ /'
    grep -qE "free|malloc" "$LOGS/bt.txt" || die "bt 里没有 free/malloc 帧"
    grep -q "heap_overflow.c:" "$LOGS/bt.txt" || die "bt 里没有业务行"
    local line
    line=$(grep -oE "heap_overflow.c:[0-9]+" "$LOGS/bt.txt" | head -1)
    ok "崩溃链闭合：$line（free(b) 检测到元数据损坏）→ malloc_printerr → abort"
    note "案发行不在 bt 里——memset 在 main 里正常返回了；两层结论要靠程序自述 C/D 与 valgrind"

    step "valgrind" "交叉印证：valgrind 在越界写发生当场拦截（定位案发行）"
    valgrind ./build/heap_overflow >"$LOGS/valgrind.txt" 2>&1 || true
    grep -E "Invalid write|bytes after|allocated by" "$LOGS/valgrind.txt" | head -3 | sed 's/^/  │ /'
    grep -q "Invalid write" "$LOGS/valgrind.txt" || die "valgrind 没报 Invalid write"
    local wline
    wline=$(grep -A4 "Invalid write" "$LOGS/valgrind.txt" | grep -oE "heap_overflow.c:[0-9]+" | head -1)
    [ -n "$wline" ] || die "valgrind 没给出案发行"
    ok "valgrind 指认案发行：$wline（memset 越界写）—— 与崩溃行形成两层结论"

    step "verdict" "两层结论与堆 chunk 头原理"
    {
        echo "崩溃点：free(b) —— glibc 检测 chunk 元数据损坏（本案报 double free or corruption (out)）"
        echo "案发现场：memset(a, 'A', 40) —— 越过 a 的可用区 16 字节，砸坏 b 的 size 字段并渗入其数据区开头"
        echo "原理：glibc 小块前有 chunk 头（prev_size/size），越界写直接改写邻居的记账字段"
        echo "方法：先 core 定崩溃点，再 valgrind 指案发行——两者互证才能定责"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "两层结论与原理落盘 logs/verdict.txt"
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
