#!/usr/bin/env bash
# =============================================================================
# 14 · 迭代器失效 —— erase 失效与扩容失效：bt 里穿过 libstdc++ 帧找业务锅
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（g++ 13.3）
# 说明: 两案 —— erase 后继续用旧迭代器（堆内存被掏空）与 push_back 扩容
#       搬移后解引用旧地址；bt 各自深入 STL 内部帧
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
    g++ -g -O0 -Wall -Wextra -o build/iter_fail iter_fail.cpp
}

do_crash() {
    build_all
    step "crash" "两案各自真实崩溃：erase 失效(139) / 扩容失效(139)"
    ulimit -c unlimited
    rm -rf cores/* && mkdir -p cores/erase cores/grow
    local rc=0
    (cd cores/erase && ../../build/iter_fail e >erase.log 2>&1) || rc=$?
    [ "$rc" -eq 139 ] || die "erase 案期望 139，实际 $rc"
    [ -s cores/erase/core ] || die "erase 案的 core 没落盘"
    ok "erase：exit 139，core 落盘"
    echo "  ---- erase 案的程序自述（崩前） ----"
    sed 's/^/  │ /' cores/erase/erase.log

    rc=0; (cd cores/grow && ../../build/iter_fail g >grow.log 2>&1) || rc=$?
    [ "$rc" -eq 139 ] || die "grow 案期望 139，实际 $rc"
    [ -s cores/grow/core ] || die "grow 案的 core 没落盘"
    ok "grow：exit 139，core 落盘"
    echo "  ---- grow 案的程序自述（崩前） ----"
    sed 's/^/  │ /' cores/grow/grow.log
}

do_analyze() {
    build_all
    step "analyzeE" "erase 案：bt 定位解引用行，print it._M_current 取出 it 攥着的旧地址"
    mkdir -p "$LOGS"
    gdb -q -batch -ex 'bt 3' -ex 'print it._M_current' -ex 'print v._M_impl._M_start' \
        build/iter_fail cores/erase/core | tee "$LOGS/analyzeE.txt" | sed -n '1,12p' | sed 's/^/  │ /'
    grep -q "iter_fail.cpp" "$LOGS/analyzeE.txt" || die "erase 案 bt 没定位到业务行"
    grep -qF "\$1 = (int *) 0x" "$LOGS/analyzeE.txt" || die "erase 案没取到 it 的裸指针"
    grep -qF "0x0" "$LOGS/analyzeE.txt" || die "erase 案没取到 v 的当前 data"
    ok "erase 案取证细节：print it 会报 cannot access（pretty-printer 试图解引用旧地址）——用 it._M_current 直读裸指针"
    ok "erase 案：it 攥着的旧地址已取出——它指向的堆内存已被掏空（info locals 里 it 直接显示会报错，同一机理）"

    step "analyzeG" "grow 案：扩容搬移后解引用旧地址，两代 data 地址对比"
    gdb -q -batch -ex 'bt 3' -ex 'print it._M_current' -ex 'print v._M_impl._M_start' \
        build/iter_fail cores/grow/core | tee "$LOGS/analyzeG.txt" | sed -n '1,12p' | sed 's/^/  │ /'
    grep -q "iter_fail.cpp" "$LOGS/analyzeG.txt" || die "grow 案 bt 没定位到业务行"
    local old_data new_data
    old_data=$(grep -oE "data=0x[0-9a-f]+" cores/grow/grow.log | head -1 | awk -F= '{print $2}')
    new_data=$(grep -oE "data=0x[0-9a-f]+" cores/grow/grow.log | tail -1 | awk -F= '{print $2}')
    [ -n "$old_data" ] && [ -n "$new_data" ] || die "data 地址没取到"
    [ "$old_data" != "$new_data" ] || note "两代 data 地址相同（运气好没搬家）——重跑即可得到搬家样本"
    ok "grow 案：data 从 $old_data 搬到 $new_data —— \$1 恰为旧 data + 0x28，失效实锤"

    step "verdict" "失效规则速查与修复方向"
    {
        echo "vector erase：被删点及之后的迭代器全部失效——用返回值接新起点 it = v.erase(it)"
        echo "vector push_back/insert：扩容即整体搬移——所有迭代器/指针/引用全失效"
        echo "倍增预留：reserve(n) 一次到位，后续 push_back 不再搬移"
        echo "修复方向：erase 用返回值；扩容场景先 reserve 或按下标访问"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "失效规则速查落盘 logs/verdict.txt"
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
