#!/usr/bin/env bash
# =============================================================================
# 07 · 数组越界读写 —— 崩溃点 ≠ 案发现场：金丝雀案 / 替死鬼案 / 保护器案
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像
# 说明: A/B 用 -fno-stack-protector 看"裸奔"行为（越界写坏邻居/返回地址），
#       C 用默认 -fstack-protector-strong 看 glibc 金丝雀的现代防线（SIGABRT）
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
    # A/B 关掉栈保护器：Ubuntu 默认 -fstack-protector-strong 会拦下 arr[4]，
    # 关掉才能看到"没有保护器时越界写坏谁"的经典行为（C 案保留默认保护器）
    gcc -g -O0 -Wall -Wextra -fno-stack-protector -o build/guard_canary guard_canary.c
    gcc -g -O0 -Wall -Wextra -fno-stack-protector -o build/sink_shooter sink_shooter.c
    gcc -g -O0 -Wall -Wextra                            -o build/guard_protected guard_canary.c
}

do_crash() {
    build_all
    step "crash" "三案各自真实崩溃：A 金丝雀(139) / B 替死鬼(139) / C 保护器(134 SIGABRT)"
    ulimit -c unlimited
    mkdir -p cores && rm -rf cores/*
    local rc=0
    mkdir -p cores/guard
    ( cd cores/guard && ../../build/guard_canary >/dev/null 2>&1 ) || rc=$?
    [ "$rc" -eq 139 ] || die "guard_canary 期望 139，实际 $rc"
    ok "guard：exit 139（金丝雀被踩 → 检测点主动崩）"

    rc=0; mkdir -p cores/sink && ( cd cores/sink && ../../build/sink_shooter >/dev/null 2>&1 ) || rc=$?
    [ "$rc" -eq 139 ] || die "sink_shooter 期望 139，实际 $rc"
    ok "sink：exit 139（脏指针递进下游函数才崩）"

    rc=0; mkdir -p cores/protected && ( cd cores/protected && ../../build/guard_protected >protected.log 2>&1 ) || rc=$?
    [ "$rc" -eq 134 ] || die "guard_protected 期望 134（SIGABRT），实际 $rc"
    grep -q "stack smashing" cores/protected/protected.log \
        || die "保护器案没出现 stack smashing 横幅"
    ok "protected：exit 134（glibc 金丝雀拦下越界，SIGABRT）"
    echo "  ---- 保护器案的横幅 ----"
    sed 's/^/  │ /' cores/protected/protected.log
}

do_analyze() {
    build_all
    step "analyzeA" "案 A：bt 定位检测点，脏值指认真凶（越界写本身不崩）"
    mkdir -p "$LOGS"
    gdb -q -batch -ex bt -ex 'info locals' \
        build/guard_canary cores/guard/core | tee "$LOGS/analyzeA.txt" | sed -n "1,9p" | sed 's/^/  │ /'
    grep -q "in process" "$LOGS/analyzeA.txt" || die "案 A bt 里没有 process 帧"
    grep -qE "guard = " "$LOGS/analyzeA.txt" || die "案 A 没取到 guard 脏值"
    local gv
    gv=$(grep -oE "guard = [0-9]+" "$LOGS/analyzeA.txt" | head -1 | awk '{print $3}')
    [ "$gv" != "286331153" ] || die "案 A guard 未被踩（仍是期望值）——布局变了，人工检查"
    ok "案 A：guard = $gv（十进制，hex 即 0x$(printf %x $gv)）——脏值恰好等于 arr[4]=i*10 的落笔，指认越界写"
    note "崩溃行是检测点（*(int*)0），案发行是 for 循环的 arr[i]——同一 core 两层结论"

    step "analyzeB" "案 B：崩溃在 sink，真凶在 shooter —— 崩溃点 ≠ 案发现场"
    gdb -q -batch -ex 'bt 5' -ex 'frame 0' -ex 'info args' \
        build/sink_shooter cores/sink/core | tee "$LOGS/analyzeB.txt" | sed -n "1,12p" | sed 's/^/  │ /'
    if grep -q "in sink" "$LOGS/analyzeB.txt"; then
        ok "案 B：#0 崩在 sink（路过型帧）"
        gdb -q -batch -ex 'frame 1' -ex 'info locals' \
            build/sink_shooter cores/sink/core >>"$LOGS/analyzeB.txt"
        grep -q "5a5a" "$LOGS/analyzeB.txt" \
            || die "案 B frame 1 没找到 5a5a 脏值签名"
        ok "案 B：frame 1（shooter）的 p 已是 5a5a 签名脏值 —— 案发行锁定 arr[i] 循环"
    else
        grep -q "5a5a" "$LOGS/analyzeB.txt" || die "案 B 既没崩在 sink 也没见 5a5a 签名"
        ok "案 B：0x5a5a 签名出现在 bt（返回地址被踩）—— 越界写直接砸了控制流"
    fi
    note "两层结论：崩溃点（sink 或被砸的返回地址）≠ 案发现场（shooter 的 for 循环）"

    step "analyzeC" "案 C：glibc 金丝雀的现代防线 —— 崩在 __stack_chk_fail"
    gdb -q -batch -ex bt build/guard_protected cores/protected/core \
        | tee "$LOGS/analyzeC.txt" | sed -n "1,8p" | sed 's/^/  │ /'
    grep -q "stack_chk_fail\|__stack_chk" "$LOGS/analyzeC.txt" \
        || die "案 C bt 里没有 __stack_chk_fail 链"
    ok "案 C：bt 显示 __stack_chk_fail → abort 链，横幅与 core 互相印证"
    note "现代 Linux 默认 -fstack-protector-strong：越界写先砸保护者的金丝雀，exit 134"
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
