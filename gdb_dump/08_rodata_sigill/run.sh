#!/usr/bin/env bash
# =============================================================================
# 08 · 只读段与非法指令 —— SIGSEGV(ACCERR) 与 SIGILL 的分野：信号家族定性
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像
# 说明: 两案 —— 写 .rodata 只读页(SIGSEGV, si_code=ACCERR) / 跳进全零可执行页
#       执行未定义指令(SIGILL)；SIGBUS(7) 的典型成因在 verdict 一并给出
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
    gcc -g -O0 -Wall -Wextra -o build/rodata_write rodata_write.c
    gcc -g -O0 -Wall -Wextra -o build/sigill_jump  sigill_jump.c
}

do_crash() {
    build_all
    step "crash" "两案各自真实崩溃：写只读段(139) / 非法指令(132)"
    ulimit -c unlimited
    mkdir -p cores && rm -rf cores/*
    local rc=0
    mkdir -p cores/rodata && (cd cores/rodata && ../../build/rodata_write) || rc=$?
    [ "$rc" -eq 139 ] || die "rodata_write 期望 139，实际 $rc"
    [ -s cores/rodata/core ] || die "rodata 的 core 没落盘"
    ok "rodata：exit 139，core 落盘（信号 SIGSEGV，权限型）"

    rc=0; mkdir -p cores/sigill && (cd cores/sigill && ../../build/sigill_jump) || rc=$?
    [ "$rc" -eq 132 ] || die "sigill_jump 期望 132（128+SIGILL(4)），实际 $rc"
    [ -s cores/sigill/core ] || die "sigill 的 core 没落盘"
    ok "sigill：exit 132，core 落盘（信号 SIGILL）"
}

do_analyze() {
    build_all
    step "analyzeR" "案 R（只读段）：si_code=ACCERR，故障地址落在 .rodata 区间"
    mkdir -p "$LOGS"
    local code addr sym lo hi
    code=$(gdb -q -batch -ex 'print $_siginfo.si_code' build/rodata_write cores/rodata/core \
        | awk '/^\$/{print $NF; exit}')
    [ "$code" = "2" ] || die "案 R si_code 期望 2（SEGV_ACCERR），实际 $code"
    ok "案 R：si_code=2（SEGV_ACCERR）—— 地址已映射但权限不符，区别于 MAPERR(1)"

    addr=$(gdb -q -batch -ex 'print $_siginfo._sifields._sigfault.si_addr' \
        build/rodata_write cores/rodata/core | awk '/^\$/{print $NF; exit}')
    sym=$(gdb -q -batch -ex "info symbol $addr" build/rodata_write cores/rodata/core | tail -1)
    echo "  │ si_addr=$addr → $sym"
    # si_addr 是运行时地址（带 ASLR 基址）：减去加载基址再与 .rodata 静态区间对账
    gdb -q -batch -ex 'info proc mappings' build/rodata_write cores/rodata/core \
        | grep '/work/build/rodata_write' | head -1 | awk '{print $1}' > "$LOGS/base.txt"
    local base roff rsize off
    base=$(cat "$LOGS/base.txt")
    read -r roff rsize < <(readelf -SW build/rodata_write | awk '/\.rodata/ {print $5, $6}')
    roff=$((10#$(printf %d $((16#0$roff))))); rsize=$((16#0$rsize))
    off=$(( addr - base ))
    if [ "$off" -ge "$((roff))" ] && [ "$off" -lt "$(( roff + rsize ))" ]; then
        ok "案 R：si_addr-$base=0x$(printf %x $off) 落在 .rodata 段内（readelf -SW：[0x$(printf %x $roff), 0x$(printf %x $(( roff + rsize ))))）—— 只读段实锤"
    else
        die "案 R：si_addr-$base=0x$(printf %x $off) 不在 .rodata 区间 —— 布局变了，人工检查"
    fi

    step "analyzeI" "案 I（非法指令）：SIGILL，bt #0 是无名帧，反汇编见未定义指令"
    gdb -q -batch -ex 'bt 3' -ex 'info registers pc' -ex 'x/i $pc' \
        build/sigill_jump cores/sigill/core | tee "$LOGS/analyzeI.txt" | sed -n '1,12p' | sed 's/^/  │ /'
    grep -q "signal SIGILL" "$LOGS/analyzeI.txt" || die "案 I 不是 SIGILL"
    grep -qE "in \?\? \(\)" "$LOGS/analyzeI.txt" || die "案 I bt #0 不是无名帧"
    local pc illinsn
    pc=$(gdb -q -batch -ex 'info registers pc' build/sigill_jump cores/sigill/core | awk '/^pc/{print $2; exit}')
    illinsn=$(gdb -q -batch -ex "x/i $pc" build/sigill_jump cores/sigill/core | grep -oE "(undefined|udf).*")
    [ -n "$illinsn" ] || die "案 I pc 处不是未定义指令"
    ok "案 I：SIGILL，#0 无名帧，$pc 处反汇编 = undefined —— 全零字节的 arm64 UDF"
    note "disassemble 反推：pc 不在任何符号区间（info symbol 报 no symbol），调用方是 main 的野跳"

    step "verdict" "三种硬件异常的分野（附带 SIGBUS 的典型成因）"
    {
        echo "SIGSEGV(11) MAPERR=1  访问未映射地址        （NULL 家族 / 野指针，项目 4/5）"
        echo "SIGSEGV(11) ACCERR=2  地址已映射权限不符    （写 .rodata / 改代码段，本案 R）"
        echo "SIGILL(4)             非法/未定义指令       （野跳到数据当代码，本案 I）"
        echo "SIGBUS(7)             总线错误：对齐/页边界   （mmap 截断后访问尾部，罕见但真实）"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "信号家族定性表：exit 码 / si_code / 反汇编三方对账"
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
