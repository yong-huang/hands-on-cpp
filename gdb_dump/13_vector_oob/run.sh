#!/usr/bin/env bash
# =============================================================================
# 13 · vector 越界 —— operator[] 无检查 vs _GLIBCXX_ASSERTIONS 断言拦截
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（g++ 13.3，libstdc++ 断言宏）
# 说明: 同一源码两版 —— release(-O2) 越界读真实 SIGSEGV / -D_GLIBCXX_ASSERTIONS
#       越界当场终止并打印断言消息（含越界下标）；bt 对照两种 #0 形态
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
    g++ -g -O2 -Wall -Wextra          -o build/vo_release  vector_oob.cpp
    g++ -g -O2 -Wall -Wextra -D_GLIBCXX_ASSERTIONS -o build/vo_assert vector_oob.cpp
}

do_crash() {
    build_all
    step "crash" "release 版真实 SIGSEGV（139）；assert 版当场终止（134）"
    ulimit -c unlimited
    rm -rf cores/* && mkdir -p cores/release cores/assert
    local rc=0
    (cd cores/release && ../../build/vo_release >release.log 2>&1) || rc=$?
    [ "$rc" -eq 139 ] || die "release 版期望 139，实际 $rc"
    [ -s cores/release/core ] || die "release 版的 core 没落盘"
    ok "release：exit 139，core 落盘（operator[] 裸奔到底）"

    rc=0; (cd cores/assert && ../../build/vo_assert >assert.log 2>&1) || rc=$?
    [ "$rc" -eq 134 ] || die "assert 版期望 134（SIGABRT），实际 $rc"
    grep -qE "Assertion .*failed" cores/assert/assert.log \
        || die "assert 版没打印断言消息"
    ok "assert：exit 134，当场拦截"
    echo "  ---- assert 版的断言消息（stderr 原文） ----"
    sed 's/^/  │ /' cores/assert/assert.log | head -6
}

do_analyze() {
    build_all
    step "analyzeR" "release core：bt #0 深入 vector 内部帧（operator[] 内联后的形态）"
    mkdir -p "$LOGS"
    gdb -q -batch -ex 'bt 4' -ex 'frame 0' -ex 'info registers pc' \
        build/vo_release cores/release/core | tee "$LOGS/analyzeR.txt" | sed -n '1,14p' | sed 's/^/  │ /'
    grep -q "signal SIGSEGV" "$LOGS/analyzeR.txt" || die "release core 不是 SIGSEGV"
    grep -qE "vector|main" "$LOGS/analyzeR.txt" || die "bt 里没有 vector/main 帧"
    ok "release：崩溃定位完成（行号仍指 vector_oob.cpp:11 的 v[i]）"
    note "对照案发行：assert 版的断言消息行号与之相同 —— 同一源码同一行，两种防线"

    step "analyzeA" "assert 版对照：abort 链 + 断言消息与案发行互证"
    gdb -q -batch -ex 'bt 8' build/vo_assert cores/assert/core \
        | tee "$LOGS/analyzeA.txt" | sed -n '1,12p' | sed 's/^/  │ /'
    grep -q "abort" "$LOGS/analyzeA.txt" || die "assert 版 bt 里没有 abort"
    grep -qE "vector_oob.cpp:[0-9]+|stl_vector.h:[0-9]+" "$LOGS/analyzeA.txt" || die "assert 版 bt 里没有业务行"
    ok "assert：abort 链经 __glibcxx_assert_fail → operator[]（__n=0）回溯 —— 与 release 崩溃行同源"

    step "verdict" "三档边界检查的对照结论"
    {
        echo "operator[]（release 默认）：零检查，越界=未定义行为，崩点可近可远"
        echo "_GLIBCXX_ASSERTIONS：轻量断言，operator[]/at 前沿检查，越界当场 abort（消息含下标）"
        echo ".at()：永远检查，越界抛 std::out_of_range 异常（可捕获）"
        echo "debug 能跑 release 崩的经典现象：debug 构建常带断言，release 裸奔"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "三档检查对照落盘 logs/verdict.txt"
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
