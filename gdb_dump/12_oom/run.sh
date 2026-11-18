#!/usr/bin/env bash
# =============================================================================
# 12 · 内存耗尽与 OOM —— 有 core 的死法（malloc NULL 解引用）与没 core 的死法
#     （cgroup OOM Killer 击杀）
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（宿主机 orchestration：案 A 在容器内跑，
#       案 B 的 OOM 容器必须由宿主机 docker 直接管理——容器里没有 docker）
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
note() { echo "  ⚠️  $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

IMAGE="gdb-lab:ubuntu24"
LOGS=logs
OOM_NAME="gdb-oom-demo-$$"

# ---------- 容器内路径（gdb 可用）：只负责案 A 与断案 ----------
container_crashA() {
    step "crashA" "案 A：ulimit -v 限虚拟内存 → malloc 返回 NULL → 解引用（139 + core）"
    ulimit -c unlimited
    rm -rf cores/* && mkdir -p cores/null
    local rc=0
    (cd cores/null && ulimit -v 500000 && ../../build/oom_demo null >null.log 2>&1) || rc=$?
    [ "$rc" -eq 139 ] || die "案 A 期望 139（SIGSEGV），实际 $rc"
    [ -s cores/null/core ] || die "案 A 的 core 没落盘"
    ok "案 A：exit 139，core 落盘（malloc NULL 解引用——有 core 的死法）"
    echo "  ---- 程序自述 ----"
    sed 's/^/  │ /' cores/null/null.log
}

container_analyze() {
    step "analyzeA" "案 A 断案：NULL 检查缺失行的定位"
    mkdir -p "$LOGS"
    gdb -q -batch -ex bt -ex 'frame 0' -ex 'info locals' \
        build/oom_demo cores/null/core | tee "$LOGS/analyzeA.txt" | sed -n '1,10p' | sed 's/^/  │ /'
    grep -q "oom_demo.c:17" "$LOGS/analyzeA.txt" || die "案 A bt 没定位到解引用行"
    ok "案 A：崩溃行 oom_demo.c:17（p[0]='X'）—— malloc NULL 检查缺失"

    step "verdict" "两种死法的对照"
    {
        echo "案 A：malloc 失败返回 NULL → 用户代码解引用 → SIGSEGV → 有 core"
        echo "      证据链完整：bt 定位检查缺失行，修复方向是判空或 abort（fast-fail）"
        echo "案 B：物理内存耗尽 → 内核 OOM Killer 直接 SIGKILL → 无 core"
        echo "      证据链靠外围：OOMKilled 状态 + 容器日志 + dmesg；修复方向是修泄漏/限流"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "两种死法的判别：有 core 查代码，没 core 查平台（OOMKilled/dmesg）"
}

# ---------- 宿主机路径：案 B 的 OOM 容器 ----------
host_oom() {
    step "crashB" "案 B：独立容器限 100MB 内存 → 泄漏至 OOM Killer 击杀（137、无 core）"
    docker rm -f "$OOM_NAME" >/dev/null 2>&1 || true
    local rc=0
    docker run --name "$OOM_NAME" --memory=100m -v "$PWD":/work -w /work \
        "$IMAGE" ./build/oom_demo leak >"$LOGS/oom_container.log" 2>&1 || rc=$?
    [ "$rc" -eq 137 ] || die "案 B 期望 137（128+SIGKILL(9)），实际 $rc"
    local killed
    killed=$(docker inspect "$OOM_NAME" --format '{{.State.OOMKilled}}')
    [ "$killed" = "true" ] || die "案 B OOMKilled 期望 true，实际 $killed"
    ok "案 B：exit 137，docker inspect OOMKilled=true（无 core 的死法）"
    ok "案 B：没有生成任何 core（OOM Kill 不产生转储）"
    echo "  ---- 泄漏进程的最后时刻（容器日志尾部） ----"
    tail -3 "$LOGS/oom_container.log" | sed 's/^/  │ /'

    step "oomlog" "内核侧佐证：OrbStack VM dmesg 的 OOM 记录（节选）"
    docker run --rm --privileged gdb-lab:ubuntu24 \
        dmesg 2>/dev/null | grep -iE "oom-kill|out of memory" | tail -3 > "$LOGS/dmesg_oom.txt" \
        && sed 's/^/  │ /' "$LOGS/dmesg_oom.txt" \
        || echo "  │ （dmesg 不可访问；docker inspect OOMKilled=true 已是充分证据）"
    docker rm -f "$OOM_NAME" >/dev/null
}

# ---------- 宿主编排入口 ----------
if ! command -v gdb >/dev/null 2>&1; then
    command -v docker >/dev/null 2>&1 || die "需要 docker（本仓库用 OrbStack）"
    docker image inspect "$IMAGE" >/dev/null 2>&1 \
        || die "缺镜像 $IMAGE —— 构建步骤见 docs/gdb-core-dump.md 的「环境配置」"
    host_target="${1:-all}"
    step "enter-container" "宿主机没有 gdb —— 案 A 送进容器执行；案 B 由宿主机 docker 管理"
    docker run --rm -v "$PWD":/work -w /work --ulimit core=-1 "$IMAGE" \
        bash ./run.sh "${host_target/#crash/crashA}"
    case "$host_target" in
        crash|all|crashB) host_oom ;;
    esac
    if [ "$host_target" = "all" ] || [ "$host_target" = "analyze" ]; then
        docker run --rm -v "$PWD":/work -w /work --ulimit core=-1 "$IMAGE" \
            bash ./run.sh analyze
    fi
    exit 0
fi

# ---------- 容器内执行体 ----------
build_all() {
    mkdir -p build
    gcc -g -O0 -Wall -Wextra -o build/oom_demo oom_demo.c
}

do_clean() {
    step "clean" "删除产物（容器路径）；宿主机路径另有 docker 清理"
    rm -rf build cores "$LOGS"
    ok "已清理（源码/脚本保留，重跑 ./run.sh 即可重来）"
}

main() {
    local target="${1:-all}"
    case "$target" in
        crashA)   build_all; container_crashA ;;
        analyze)  build_all; container_analyze ;;
        all)      build_all; container_crashA; container_analyze ;;
        clean)    do_clean ;;
        crash|crashB|oom)
            die "crash/crashB 需要宿主机 docker：请在宿主机执行 ./run.sh crash（容器内不可用）" ;;
        *) echo "可用: crash | analyze | clean | all" >&2; exit 1 ;;
    esac
}
main "$@"
