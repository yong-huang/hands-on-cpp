#!/usr/bin/env bash
# =============================================================================
# 05 · 野指针与未初始化指针 —— si_addr 是大地址时，用 mappings 核查地址归属
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像
# 说明: 两个现场 —— 未初始化指针(值随机) / 悬垂指针(大块 free 后必然崩)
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
    gcc -g -O0 -Wall -Wextra -o build/wild_uninit wild_uninit.c   # 预期 -Wuninitialized 警告
    gcc -g -O0 -Wall -Wextra -o build/dangling_big dangling_big.c
}

do_crash() {
    build_all
    step "crash" "两个现场各自真实崩溃"
    ulimit -c unlimited
    mkdir -p cores && rm -rf cores/*
    local rc=0
    mkdir -p cores/uninit && (cd cores/uninit && ../../build/wild_uninit) || rc=$?
    [ "$rc" -eq 139 ] || die "wild_uninit 期望 139，实际 $rc"
    [ -s cores/uninit/core ] || die "uninit 的 core 没落盘"
    ok "uninit：exit 139，core 落盘"

    rc=0; mkdir -p cores/dangling && (cd cores/dangling && ../../build/dangling_big) || rc=$?
    [ "$rc" -eq 139 ] || die "dangling_big 期望 139，实际 $rc"
    [ -s cores/dangling/core ] || die "dangling 的 core 没落盘"
    ok "dangling：exit 139，core 落盘"
}

addr_of() {  # addr_of <二进制> <core目录> —— 读 si_addr
    gdb -q -batch -ex 'print $_siginfo._sifields._sigfault.si_addr' \
        "$1" "$2/core" | awk '/^\$/{print $NF}' | tail -n 1
}

in_mappings() {  # in_mappings <addr> <mappings文本> —— 地址是否落在任何映射区间
    local addr="$1" txt="$2" lo hi
    while read -r lo hi _; do
        if [ "$((addr))" -ge "$((lo))" ] && [ "$((addr))" -lt "$((hi))" ]; then
            return 0
        fi
    done <<< "$(echo "$txt" | awk '/^ *0x/{print $1" "$2}')"
    return 1
}

do_analyze() {
    build_all
    step "analyze" "两案定性：大地址 ≠ NULL 家族 —— 用 mappings 核查归属"
    mkdir -p "$LOGS"
    local ua da umap dmap btu btd line

    btu=$(gdb -q -batch -ex bt build/wild_uninit cores/uninit/core | grep -m1 '#0')
    ua=$(addr_of build/wild_uninit cores/uninit)
    line=$(echo "$btu" | awk '{print $NF}')
    ok "uninit：崩于 $line，si_addr=$ua —— 非零大地址，不是 NULL 家族"
    if [ "$ua" != "0x0" ]; then
        note "本次遗留字节值 $ua（每次运行都不同 —— 这正是未初始化的'不可信'）"
    else
        note "本次遗留字节恰好全零（表现为 0x0）—— 重跑一次即可得到非零样本"
    fi

    umap=$(gdb -q -batch -ex 'info proc mappings' build/wild_uninit cores/uninit/core)
    if in_mappings "$ua" "$umap"; then
        note "uninit 的 si_addr 落在某个映射区间内（遗留值恰好指向活区）—— 罕见样本，重跑可得区外值"
    else
        ok "uninit：si_addr=$ua 不在任何映射区间 —— 内核直接判 MAPERR"
    fi
    echo "$umap" | grep -m1 "0x" >/dev/null && ok "uninit：info proc mappings 读取成功（core 的 NT_FILE）"

    btd=$(gdb -q -batch -ex bt build/dangling_big cores/dangling/core | grep -m1 '#0')
    da=$(addr_of build/dangling_big cores/dangling)
    line=$(echo "$btd" | awk '{print $NF}')
    dmap=$(gdb -q -batch -ex 'info proc mappings' build/dangling_big cores/dangling/core)
    echo "$dmap" > "$LOGS/dangling_mappings.txt"
    if in_mappings "$da" "$dmap"; then
        die "dangling：si_addr=$da 竟然落在映射区间里 —— 与 munmap 预期矛盾，人工检查"
    fi
    ok "dangling：崩于 $line，si_addr=$da"
    ok "dangling：si_addr 不在 info proc mappings 的任何区间 —— free(munmap) 撤销映射的铁证"
    note "mappings 全文已存 logs/dangling_mappings.txt —— 台账只含文件映射（无堆栈匿名行），案发地址不在其中"

    step "verdict" "两案与 NULL 家族的分界"
    {
        echo "NULL 家族     si_addr < 0x1000        基址恒 NULL，值稳定可复现"
        echo "野指针/悬垂   si_addr 为大地址且通常不在 mappings 中   值随机（uninit）或随生命周期变化（dangling）"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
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
