#!/usr/bin/env bash
# =============================================================================
# 10 · double free —— glibc tcache key 检测：SIGABRT 134 的生成链与 core 断案
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（glibc 2.39 / valgrind 3.22）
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
    gcc -g -O0 -Wall -Wextra -o build/df_test df_test.c
}

do_crash() {
    build_all
    step "crash" "同一指针 free 两次：glibc 检测 → abort → SIGABRT 真实生成 core"
    ulimit -c unlimited
    rm -rf cores/* && mkdir -p cores/df
    local rc=0
    (cd cores/df && ../../build/df_test >df_stderr.log 2>&1) || rc=$?
    [ "$rc" -eq 134 ] || die "df_test 期望 134（128+SIGABRT(6)），实际 $rc"
    [ -s cores/df/core ] || die "df 的 core 没落盘"
    ok "df：exit 134，core 落盘"
    grep -q "double free detected" cores/df/df_stderr.log \
        || die "stderr 里没有 double free 消息"
    ok "stderr 横幅：$(grep -o 'free().*' cores/df/df_stderr.log | head -1)"
    echo "  ---- 程序自述与 glibc 消息（stderr 原文） ----"
    sed 's/^/  │ /' cores/df/df_stderr.log
}

do_analyze() {
    build_all
    step "analyze" "core 断案：abort 调用链回溯到第二次 free 的业务行"
    mkdir -p "$LOGS"
    gdb -q -batch -ex 'bt 12' \
        build/df_test cores/df/core | tee "$LOGS/bt.txt" | sed -n '1,16p' | sed 's/^/  │ /'
    grep -q "abort" "$LOGS/bt.txt" || die "bt 里没有 abort 帧"
    grep -q "df_test.c:" "$LOGS/bt.txt" || die "bt 里没有业务行"
    local line
    line=$(grep -oE "df_test.c:[0-9]+" "$LOGS/bt.txt" | head -1)
    ok "案发链闭合：$line（第二次 free）→ malloc_printerr → abort → SIGABRT"
    note "stderr 横幅（crash 步捕获）与 bt 的 malloc_printerr 帧互相印证 —— 消息与现场同源"

    step "valgrind" "交叉印证：valgrind 在第二次 free 当场报 Invalid free"
    valgrind ./build/df_test >"$LOGS/valgrind.txt" 2>&1 || true
    grep -E "Invalid free|block.*free'd" "$LOGS/valgrind.txt" | head -3 | sed 's/^/  │ /'
    grep -q "Invalid free" "$LOGS/valgrind.txt" || die "valgrind 没报 Invalid free"
    ok "valgrind 印证：double free 被当场指认（含第一次 free 的分配栈）"

    step "verdict" "tcache key 检测原理与问答"
    {
        echo "第一次 free：块入 tcache 链首，偏移 8 写入随机 key"
        echo "第二次 free：glibc 发现块头 key 仍是 tcache 标识 → 遍历链表确认 → 判 double free"
        echo "结论：glibc 2.29+ 的 key 机制（2.34 起随机化）把'静默的双引用'变成确定性 abort（SIGABRT 134）"
        echo "core 里能复活错误消息吗？能——bt #5 的参数里就写着完整消息文本（malloc_printerr 的 str 参数）；"
        echo "消失的只是 stderr 的输出行为本身，消息与调用链都定格在 core 里"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "原理与问答落盘 logs/verdict.txt"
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
