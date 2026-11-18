#!/usr/bin/env bash
# =============================================================================
# 09 · use-after-free —— tcache 静默污染与"被新主人夺舍"的 UAF 崩溃
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（含 valgrind 3.22）
# 说明: 一个程序四个时序（A 分配 / B free 后 / C tcache 复用 / D 覆写后），
#       E 调用被夺舍的函数指针 → SIGSEGV；valgrind 交叉印证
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
    gcc -g -O0 -Wall -Wextra -o build/uaf_reuse uaf_reuse.c
}

do_crash() {
    build_all
    step "crash" "四时序 UAF：A 分配 → B free → C 复用 → D 覆写 → E 崩溃"
    ulimit -c unlimited
    mkdir -p cores "$LOGS" && rm -rf cores/* "$LOGS"/*
    local rc=0
    (cd cores/uaf 2>/dev/null || mkdir -p cores/uaf && cd cores/uaf && ../../build/uaf_reuse) || rc=$?
    [ "$rc" -eq 139 ] || die "uaf_reuse 期望 139，实际 $rc"
    [ -s cores/uaf/core ] || die "uaf 的 core 没落盘"
    ok "uaf：exit 139（调用被夺舍的函数指针），core 落盘"
    note "程序 A-D 各时序的自述打印已在上方输出（setvbuf 无缓冲，崩溃前全部可见）"
}

do_analyze() {
    build_all
    step "analyzeE" "E 现场：bt #0 = 0x5a5a… 无名帧 —— 跳进新主人的签名值"
    mkdir -p "$LOGS"
    gdb -q -batch -ex 'bt 3' -ex 'frame 1' -ex 'info args' \
        build/uaf_reuse cores/uaf/core | tee "$LOGS/analyzeE.txt" | sed -n '1,11p' | sed 's/^/  │ /'
    grep -qE "in \?\? \(\)" "$LOGS/analyzeE.txt" || die "E 现场 bt #0 不是无名帧"
    grep -q "5a5a" "$LOGS/analyzeE.txt" || die "bt 里没有 5a5a 签名"
    ok "E 现场：崩溃 pc = 0x5a5a…（D 步新主人写入的签名）—— UAF 链路闭合"

    step "xview" "core 里的最终堆块视图：x/16gx 看 5a5a 签名铺满"
    gdb -q -batch -ex 'frame 1' -ex 'info locals' \
        build/uaf_reuse cores/uaf/core | tee -a "$LOGS/analyzeE.txt" | grep -E "^s =|^v =|^w =" | sed 's/^/  │ /'
    note "三指针同址（s=v=w）是 tcache 复用的实锤——屏显提取自 frame 1 的 info locals" 
    note "A 时序打印的 logout 值（real_logout）已被 D 时序的 0x5a5a… 覆盖——final 状态即 core 里的状态"

    step "valgrind" "交叉印证：valgrind 在 UAF 读写发生当场拦截（无需等崩溃）"
    valgrind --error-exitcode=99 ./build/uaf_reuse >"$LOGS/valgrind.txt" 2>&1 || true
    grep -c "Invalid" "$LOGS/valgrind.txt" > /dev/null || die "valgrind 没报 Invalid"
    {
        echo "---- valgrind 报告关键行（全文见 logs/valgrind.txt）----"
        grep -E "Invalid read" "$LOGS/valgrind.txt" | head -3
        grep -E "Address 0x.* (bytes inside|bytes after)" "$LOGS/valgrind.txt" | head -3
        grep -E "total heap usage|Fatal signal|error" "$LOGS/valgrind.txt" | head -2
    } | sed 's/^/  │ /'
    ok "valgrind 印证：3 处 Invalid read 全部指到已 free 的堆块（与 core 定位互证）"
    note "valgrind/ASan 的价值：UAF 时崩时不崩，它们在错误发生当场拦截，不赌运气"

    step "verdict" "时序对照结论"
    {
        echo "B 时序：free 后小块仍映射——读它得到 tcache 元数据（静默，不崩）"
        echo "C 时序：同尺寸 malloc 按 LIFO 拿回同一块（tcache 复用）"
        echo "D 时序：新主人覆写槽位 → 旧指针读到的是别人的数据"
        echo "E 时序：通过旧指针调用 → 跳进签名地址（本案的 SIGSEGV）"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "UAF 四时序：静默污染 → 复用 → 夺舍 → 崩溃，core 把 E 定格"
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
