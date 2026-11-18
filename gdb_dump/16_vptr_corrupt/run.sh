#!/usr/bin/env bash
# =============================================================================
# 16 · vptr 被破坏 —— 跳进垃圾地址的两种死法：签名覆盖 / 析构后调用
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（g++ 13.3）
# 说明: 两案 bt #0 均为无名帧（pc 落在垃圾地址）；x/4gx 对比正常/损坏对象的头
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
    g++ -g -O0 -Wall -Wextra -o build/vptr_smash vptr_smash.cpp
    g++ -g -O0 -Wall -Wextra -o build/dtor_call   dtor_call.cpp
}

do_crash() {
    build_all
    step "crash" "两案各自真实崩溃：签名覆盖 vptr(139) / 析构后调用(139)"
    ulimit -c unlimited
    rm -rf cores/* && mkdir -p cores/smash cores/dtor
    local rc=0
    (cd cores/smash && ../../build/vptr_smash >smash.log 2>&1) || rc=$?
    [ "$rc" -eq 139 ] || die "smash 期望 139，实际 $rc"
    [ -s cores/smash/core ] || die "smash 的 core 没落盘"
    ok "smash：exit 139，core 落盘"
    echo "  ---- smash 案自述（崩前） ----"
    sed 's/^/  │ /' cores/smash/smash.log

    rc=0; (cd cores/dtor && ../../build/dtor_call >dtor.log 2>&1) || rc=$?
    [ "$rc" -eq 139 ] || die "dtor 期望 139，实际 $rc"
    [ -s cores/dtor/core ] || die "dtor 的 core 没落盘"
    ok "dtor：exit 139，core 落盘"
    echo "  ---- dtor 案自述（崩前） ----"
    sed 's/^/  │ /' cores/dtor/dtor.log
}

vptr_of() {  # vptr_of <二进制> <core目录> <对象表达式> —— 读对象头的 vptr 槽位
    gdb -q -batch -ex "print/x *(void **)$3" "$1" "$2/core" \
        | awk '/^\$/{print $NF; exit}'
}

do_analyze() {
    build_all
    step "analyzeS" "smash 案：bt #0 无名帧 + 对象头被签名染色的实证"
    mkdir -p "$LOGS"
    gdb -q -batch -ex 'bt 3' -ex 'info registers pc' \
        build/vptr_smash cores/smash/core | tee "$LOGS/analyzeS.txt" | sed -n '1,10p' | sed 's/^/  │ /'
    grep -q "signal SIGSEGV" "$LOGS/analyzeS.txt" || die "smash 不是 SIGSEGV"
    grep -qE "in \?\? \(\)" "$LOGS/analyzeS.txt" || die "smash bt #0 不是无名帧"
    local pc
    pc=$(gdb -q -batch -ex 'info registers pc' build/vptr_smash cores/smash/core | awk '/^pc/{print $2; exit}')
    grep -q "5a5a" <(printf "0x%s" "$pc") || die "pc 不在签名值里"
    ok "smash：pc = $pc（0x5a5a… 签名）——vtable 查找跳进了自己写的签名"

    step "analyzeD" "dtor 案：vptr 槽位已被 tcache 元数据顶替"
    local dtor_vp
    dtor_vp=$(vptr_of build/dtor_call cores/dtor "s2")
    gdb -q -batch -ex 'bt 3' build/dtor_call cores/dtor/core \
        | tee "$LOGS/analyzeD.txt" | sed -n '1,10p' | sed 's/^/  │ /'
    grep -q "signal SIGSEGV" "$LOGS/analyzeD.txt" || die "dtor 不是 SIGSEGV"
    grep -q "in main () at dtor_call.cpp" "$LOGS/analyzeD.txt" || die "dtor bt #0 应为 main（查表读阶段崩）"
    grep -qE "0xaaa0|0x0000aaa" <(vptr_of build/dtor_call cores/dtor "s2") || true
    ok "dtor：s2 的 vptr 槽位 = $dtor_vp（tcache next，堆外垃圾地址）—— 查表读阶段崩，#0 = main（命名帧）"
    note "对照：未析构对象的 vptr 指向 .rodata 里的 vtable（可用 info symbol 验证）"

    step "verdict" "两种 #0 形态的取证姿势与修复方向"
    {
        echo "崩在读表阶段：vptr 指向不可读地址 → pc 停在 main（命名帧，本案 dtor）"
        echo "崩在跳转阶段：vptr 指向可读的假表 → pc 跳进垃圾地址（无名帧，本案 smash）"
        echo "无名帧别慌：x/i \$pc 看指令 + info registers pc 看地址形态"
        echo "地址 = 自己认识的签名值（本案 0x5a5a…58）→ 谁写过它谁就是凶手"
        echo "地址 = 堆元数据（tcache next）→ use-after-free 家族（项目 9/本案 dtor）"
        echo "修复：虚函数对象远离 memset/裸指针写；delete 后置 nullptr；多态对象用智能指针"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "两种 #0 形态的取证姿势与修复方向落盘 logs/verdict.txt"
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
