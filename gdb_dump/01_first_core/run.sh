#!/usr/bin/env bash
# =============================================================================
# 01 · 环境点火 —— 第一次真实 core dump：崩溃 → core 落盘 → gdb 断案
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（容器内自带 gcc 13.3 / gdb 15.1）
#       真实 Linux 服务器上可去掉 docker 直接 ./run.sh，流程完全一致
# 说明: all 不自动 clean —— ./crash 与 ./core 就是本实验的教材，
#       反复把玩后再手动执行 ./run.sh clean
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
note() { echo "  ⚠️  $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

IMAGE="gdb-lab:ubuntu24"
LOGS=logs

# ---- 环境哨兵：没有 gdb（macOS 宿主机）就把自己送进容器重跑 ----------------
if ! command -v gdb >/dev/null 2>&1; then
    command -v docker >/dev/null 2>&1 || die "需要 docker（本仓库用 OrbStack）"
    docker image inspect "$IMAGE" >/dev/null 2>&1 \
        || die "缺镜像 $IMAGE —— 构建步骤见 docs/gdb-core-dump.md 的「环境配置」"
    step "enter-container" "宿主机没有 gdb（core dump 是 Linux 工作流）—— 送进 $IMAGE 执行"
    exec docker run --rm -v "$PWD":/work -w /work --ulimit core=-1 "$IMAGE" \
        bash ./run.sh "$@"
fi

prepare() { mkdir -p "$LOGS"; }

do_crash() {
    step "build" "gcc -g -O0 编译：-g 是 gdb 报行号的前提，-O0 防止优化挪动行号"
    gcc -g -O0 -Wall -Wextra -o crash crash.c
    ok "生成 ./crash"

    step "crash" "放开 core 限制后运行 —— 程序真的会崩，崩就是预期"
    prepare
    rm -f core core.*          # 清掉上次的残留，避免误读旧现场
    ulimit -c unlimited
    echo "  core 大小上限（ulimit -c）: $(ulimit -c)"
    echo "  内核去向配置（core_pattern）: $(cat /proc/sys/kernel/core_pattern)"
    note "接下来那行 Segmentation fault (core dumped) 就是主教材"
    local rc=0
    ./crash || rc=$?
    [ "$rc" -eq 139 ] || die "期望退出码 139（128+SIGSEGV(11)），实际 $rc —— 崩的方式不对"
    note "退出码 139 = 128 + 11（SIGSEGV 的信号编号）—— 进程死于段错误"

    step "verify" "确认 core 文件真的落盘"
    [ -s core ] || die "core 没生成 —— 按 README「Pitfalls」五条逐一排查"
    ok "core 文件落盘：$(du -h core | cut -f1)（$(stat -c%s core) 字节）"
    echo "  $(file core)"
}

do_analyze() {
    step "analyze" "gdb 打开 core：./crash 供符号，./core 供现场，bt 还原死亡瞬间"
    prepare
    gdb -q -batch -ex bt -ex 'info args' ./crash ./core | tee "$LOGS/bt.txt"
    grep -q 'in do_write (p=0x0)' "$LOGS/bt.txt" || die "bt 里没有 do_write(p=0x0) —— 断案失败"
    grep -q 'crash.c:5'           "$LOGS/bt.txt" || die "bt 里没有 crash.c:5 —— 行号没对上"
    ok "断案成功：#0 do_write（crash.c:5），info args 复核 p = 0x0"
    note "读法：#0 是崩溃点，#1 是谁调用进来的；info args/locals 能翻出崩溃帧的参数与局部变量"
}

do_clean() {
    step "clean" "删除 crash / core / logs —— 不留实验残留"
    rm -rf crash core core.* "$LOGS"
    ok "已清理（crash.c 与 run.sh 保留，重跑 ./run.sh 即可重来）"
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
