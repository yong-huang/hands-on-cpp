#!/usr/bin/env bash
# =============================================================================
# 15 · 未捕获异常 —— SIGABRT core 里的遗言挖掘：terminate 链回溯 throw 点
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（g++ 13.3）
# 说明: throw 自定义消息的 runtime_error 无人捕获 → std::terminate → abort；
#       core 里恢复异常对象消息（遗言）并回溯 throw 业务行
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
    g++ -g -O0 -Wall -Wextra -o build/uncaught uncaught.cpp
}

do_crash() {
    build_all
    step "crash" "未捕获异常：std::terminate → abort → SIGABRT 真实生成 core"
    ulimit -c unlimited
    rm -rf cores/* && mkdir -p cores/exc
    local rc=0
    (cd cores/exc && ../../build/uncaught >exc_stderr.log 2>&1) || rc=$?
    [ "$rc" -eq 134 ] || die "uncaught 期望 134（SIGABRT），实际 $rc"
    [ -s cores/exc/core ] || die "exc 的 core 没落盘"
    ok "exc：exit 134，core 落盘"
    grep -q "terminate" cores/exc/exc_stderr.log || die "stderr 没有 terminate 消息"
    ok "stderr 横幅：$(grep -oE 'terminate.*' cores/exc/exc_stderr.log | head -1)"
    echo "  ---- 程序自述与 terminate 消息（stderr 原文） ----"
    sed 's/^/  │ /' cores/exc/exc_stderr.log
}

do_analyze() {
    build_all
    step "analyze" "bt 全链：terminate 链 + 业务回溯（能不能看到 throw 帧？）"
    mkdir -p "$LOGS"
    gdb -q -batch -ex 'bt 12' \
        build/uncaught cores/exc/core | tee "$LOGS/bt.txt" | sed -n '1,16p' | sed 's/^/  │ /'
    grep -q "terminate\|abort" "$LOGS/bt.txt" || die "bt 里没有 terminate/abort"
    grep -q "uncaught.cpp" "$LOGS/bt.txt" || die "bt 里没有业务行"
    local line
    line=$(grep -oE "uncaught.cpp:[0-9]+" "$LOGS/bt.txt" | head -1)
    ok "业务回溯：$line —— 异常从这一行起飞（bt 能看到 throw 帧本身）"

    step "bequest" "遗言挖掘：strings + readelf 把消息从 core 文件里找回来"
    # 两份拷贝：格式串（.rodata 编译期）与拼接后消息（异常对象，运行期堆上）
    strings -t x cores/exc/core | grep "insufficient" | tee "$LOGS/bequest.txt" | sed 's/^/  │ /'
    grep -qF "balance=%d" "$LOGS/bequest.txt" || die "格式串副本没找到"
    grep -qF "balance=100" "$LOGS/bequest.txt" || die "拼接后消息（遗言本体）没找到"
    ok "两份运行期拷贝都在 core 里：格式串在 .rodata，完整消息在堆（异常对象）与栈（snprintf 缓冲）的副本里"

    # 文件偏移 → 虚拟地址：readelf -lW 的 LOAD 表就是映射说明书
    local foff_dec
    foff_dec=$(( 16#$(grep -F "balance=%d" "$LOGS/bequest.txt" | head -1 | awk '{print $1}' | sed 's/^0x//') ))
    local rvaddr="" loff=""
    while read -r _ off va _ fsz _; do
        local o=$(( 16#${off#0x} )) sz=$(( 16#${fsz#0x} ))
        if [ "$foff_dec" -ge "$o" ] && [ "$foff_dec" -lt "$((o+sz))" ]; then
            rvaddr="$va"; loff="$off"; break
        fi
    done < <(readelf -lW cores/exc/core | grep LOAD)
    [ -n "$rvaddr" ] || die "LOAD 表里没找到偏移所在的段"
    local vaddr=$(( 16#${rvaddr#0x} + foff_dec - 16#${loff#0x} ))
    gdb -q -batch -ex "x/s 0x$(printf %x $vaddr)" build/uncaught cores/exc/core \
        | tee -a "$LOGS/bequest.txt" | tail -1 | sed 's/^/  │ /'
    gdb -q -batch -ex "x/s 0x$(printf %x $vaddr)" build/uncaught cores/exc/core 2>/dev/null \
        | grep -qF "balance=%d" || die "gdb 按 LOAD 表换算的地址读不到格式串"
    ok "文件偏移 → 虚拟地址换算成功：gdb 直读 .rodata 里的格式串副本"

    step "verdict" "未捕获异常的终止链与对照"
    {
        echo "throw → 无 catch → std::terminate() → 内建 abort() → SIGABRT → core"
        echo "bt 自底向上：pthread_kill/raise/abort（投递）→ terminate 处理帧 → throw 业务帧"
        echo "与 catch 的差别：异常没被处理就终止；catch 块里则由业务决定（记日志/降级/重抛）"
        echo "遗言价值：异常消息常含业务上下文（本案的余额与金额），core 复活它 = 少翻一层日志"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "终止链与对照落盘 logs/verdict.txt"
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
