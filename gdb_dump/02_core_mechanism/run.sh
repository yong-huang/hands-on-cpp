#!/usr/bin/env bash
# =============================================================================
# 02 · core dump 机制解剖 —— core_pattern 占位符 / 管道 handler / core 文件 notes 区
# 用法: ./run.sh [pattern|pipe|notes|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像；本次需要 --privileged —— core_pattern 是
#       全局内核参数（不按容器隔离），只有特权容器能改；脚本退出前无条件恢复原值
# 说明: all 不自动 clean —— cores/ 与 cores_dump/ 里的 core 就是本实验教材
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
note() { echo "  ⚠️  $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

IMAGE="gdb-lab:ubuntu24"
CORES=cores            # 文件模式产物（bind mount，宿主机可见）
DUMP=cores_dump        # 管道模式产物
LOGS=logs

# ---- 环境哨兵：没有 gdb（macOS 宿主机）就把自己送进容器重跑，本次带 --privileged
if ! command -v gdb >/dev/null 2>&1; then
    command -v docker >/dev/null 2>&1 || die "需要 docker（本仓库用 OrbStack）"
    docker image inspect "$IMAGE" >/dev/null 2>&1 \
        || die "缺镜像 $IMAGE —— 构建步骤见 docs/gdb-core-dump.md 的「环境配置」"
    step "enter-container" "宿主机没有 gdb —— 送进 ${IMAGE}（--privileged：改 core_pattern 必须）"
    exec docker run --rm --privileged -v "$PWD":/work -w /work --ulimit core=-1 "$IMAGE" \
        bash ./run.sh "$@"
fi

# ---- core_pattern 是全局内核参数：保存原值，退出时无条件恢复 ----------------
ORIG_PATTERN="$(cat /proc/sys/kernel/core_pattern)"
set_pattern() { printf '%s' "$1" > /proc/sys/kernel/core_pattern; }
restore_pattern() { printf '%s' "$ORIG_PATTERN" > /proc/sys/kernel/core_pattern; }
set_pattern "$ORIG_PATTERN" 2>/dev/null \
    || die "改不了 core_pattern —— 本实验需要 privileged 容器（从宿主机执行 ./run.sh 已自动带上）"
trap restore_pattern EXIT
note "core_pattern 是全局内核参数：修改影响整台内核（所有容器共享），退出时恢复为 [$ORIG_PATTERN]"

build() {
    gcc -g -O0 -Wall -Wextra          -o crash_a       crash_a.c
    gcc -g -O0 -Wall -Wextra          -o crash_b       crash_b.c
    gcc -g -O0 -Wall -Wextra -pthread -o crash_thread  crash_thread.c
    chmod +x bin/save-core.sh
}

do_pattern() {
    step "pattern" "文件模板模式：core_pattern = /work/cores/core.%e.%p"
    build
    mkdir -p "$CORES" && rm -f "$CORES"/*
    set_pattern "/work/cores/core.%e.%p"
    ok "已设置 = $(cat /proc/sys/kernel/core_pattern)（%e=程序名 %p=PID，由内核实时展开）"
    local rc=0
    ./crash_a || rc=$?
    [ "$rc" -eq 139 ] || die "期望退出码 139（128+SIGSEGV(11)），实际 $rc"
    local f
    f=$(ls "$CORES" | head -1)
    [ -s "$CORES/$f" ] || die "core 没落盘 —— 检查路径与权限"
    ok "文件名由内核展开生成：$f（$(du -h "$CORES/$f" | cut -f1)）"
    echo "  $(file "$CORES/$f" | sed 's/^[^:]*: //' | head -c 200)"
    note "file 能读出进程身份（execfn/uid），但 file 5.45 不显示信号名 —— 信号证据在 notes 区，见 notes 步骤"
}

do_pipe() {
    step "pipe" "管道模式：core_pattern = |bin/save-core.sh %e %p %s %t"
    build
    mkdir -p "$DUMP" "$CORES" && rm -f "$DUMP"/*
    set_pattern "|/work/bin/save-core.sh %e %p %s %t"
    ok "已切换为管道模式 = $(cat /proc/sys/kernel/core_pattern)"
    local rc=0
    ./crash_a || rc=$?
    [ "$rc" -eq 139 ] || die "crash_a 期望 139，实际 $rc"
    sleep 1
    if [ -n "$(ls "$DUMP" 2>/dev/null | grep core || true)" ]; then
        ok "内核放行了管道 handler：core 已从 stdin 喂给脚本落盘（老内核行为）"
        sed 's/^/  │ /' "$DUMP/handler.log"
        return 0
    fi
    note "注意 shell 提示只有 Segmentation fault，没有 (core dumped) 后缀 —— core 被内核拒了"
    echo "  ---- dmesg 里的内核拒绝日志（core_pattern 管道 helper 只认初始 namespace） ----"
    dmesg | grep -iE "core_pattern|coredump" | tail -4 | sed 's/^/  │ /'
    note "privileged 容器能改全局 core_pattern，内核因此拒绝在非 init namespace 里起管道 handler"
    ok "容器 namespace 里管道模式不可用 —— 这正是生产容器环境的真实约束，不是实验失败"

    step "handler" "handler 契约演示：手工把 core 喂给 save-core.sh（systemd-coredump 的同款接口）"
    rm -f "$CORES"/core.*
    set_pattern "/work/cores/core.%e.%p.%s.%t"
    ok "先用文件模式收原料（占位符全家福 %e.%p.%s.%t）= $(cat /proc/sys/kernel/core_pattern)"
    rc=0; ./crash_a || rc=$?
    [ "$rc" -eq 139 ] || die "crash_a 期望 139，实际 $rc"
    rc=0; ./crash_b || rc=$?
    case "$rc" in
        132) note "crash_b 死于 SIGILL(4)：非法指令 —— x86 的 ud2" ;;
        133) note "crash_b 死于 SIGTRAP(5)：断点陷阱 —— arm64 上 __builtin_trap 编译成 brk（x86 才是 SIGILL(4)）" ;;
        *)   die "crash_b 期望 132（SIGILL）或 133（SIGTRAP），实际 $rc" ;;
    esac
    note "同一源码不同架构信号不同；arm64 上整数除零也不崩（硬件返回 0），所以 crash_b 改用自爆指令"
    ls "$CORES" | sed 's/^/  │ /'
    local raw
    for raw in "$CORES"/core.crash_*; do
        [ -e "$raw" ] || continue
        local exe sig
        exe=$(basename "$raw" | cut -d. -f2)
        sig=$(basename "$raw" | cut -d. -f4)
        bin/save-core.sh "$exe" "4242" "$sig" "$(date +%s)" < "$raw"
    done
    echo "  ---- handler 自述（stdout 会被内核丢弃，所以写 handler.log） ----"
    sed 's/^/  │ /' "$DUMP/handler.log"
    ok "handler 契约验证：argv 收占位符、stdin 收 core 字节流、落盘 cores_dump/"
}

do_notes() {
    step "notes" "解剖 core 内部：readelf -n 看 notes 区（不靠 gdb 也能读的基本事实）"
    build
    mkdir -p "$CORES" "$LOGS" && rm -f "$CORES/thread.core"
    set_pattern "/work/cores/thread.core"       # 字面路径：不含占位符，两线程快照写一份
    local rc=0
    ./crash_thread || rc=$?
    [ "$rc" -eq 139 ] || die "crash_thread 期望 139，实际 $rc"
    local C="$CORES/thread.core"
    [ -s "$C" ] || die "thread.core 没落盘"
    readelf -n "$C" | grep -E "NT_|Displaying" | tee "$LOGS/notes.txt" | sed 's/^/  │ /'
    local n
    n=$(grep -c NT_PRSTATUS "$LOGS/notes.txt" || true)
    [ "$n" -ge 2 ] || die "NT_PRSTATUS 只有 $n 条 —— 两线程应有两条快照"
    ok "NT_PRSTATUS × $n：core 是全进程快照，每个线程一份寄存器（本程序正好 2 线程）"
    note "寄存器快照在 NT_PRSTATUS 的 pr_reg 字段里；死亡证明在 NT_SIGINFO 里"

    step "siginfo" "NT_SIGINFO 死亡证明：gdb 从 core 直读信号与故障地址"
    gdb -q -batch \
        -ex 'print $_siginfo.si_signo' \
        -ex 'print $_siginfo._sifields._sigfault.si_addr' \
        ./crash_thread "$C" | tee "$LOGS/siginfo.txt" | sed 's/^/  │ /'
    grep -q "= 11" "$LOGS/siginfo.txt" || die "si_signo 不是 11 —— 与崩溃方式不符"
    ok "si_signo=11（SIGSEGV）、si_addr=0x0（踩的地址）—— 全写在 core 文件里，不需要源码"

    step "regs" "寄存器快照同一性：gdb 的 pc 读自 NT_PRSTATUS，应与 bt #0 一致"
    local pc bt0
    pc=$(gdb -q -batch -ex 'info registers pc' ./crash_thread "$C" | awk '/^pc/{print $2; exit}')
    bt0=$(gdb -q -batch -ex 'bt' ./crash_thread "$C" | awk '/#0/{print $2; exit}')
    if [ -n "$pc" ] && [ "$((pc))" = "$((bt0))" ]; then
        ok "pc = $pc = bt #0 的 $bt0 —— NT_PRSTATUS 里的快照正是 gdb 还原现场用的数据"
    else
        note "pc=$pc 与 bt #0=$bt0 表示不同，人工比对"
    fi
}

do_clean() {
    step "clean" "删除产物 —— 容器与宿主机不留实验残留"
    rm -rf crash_a crash_b crash_thread "$CORES" "$DUMP" "$LOGS"
    ok "已清理（源码与脚本保留，重跑 ./run.sh 即可重来）"
}

main() {
    local target="${1:-all}"
    case "$target" in
        pattern) do_pattern ;;
        pipe)    do_pipe ;;
        handler) do_pipe ;;   # handler 与 pipe 同属一个流程（管道不可用时演示契约）
        notes)   do_notes ;;
        clean)   do_clean ;;
        all)     do_pattern; do_pipe; do_notes ;;
        *) echo "可用: pattern | pipe | handler | notes | clean | all" >&2; exit 1 ;;
    esac
}
main "$@"
