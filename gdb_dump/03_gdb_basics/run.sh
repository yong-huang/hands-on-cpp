#!/usr/bin/env bash
# =============================================================================
# 03 · gdb 命令体系 —— 三个崩溃 × 六类命令 × gdb -batch 无人值守断案
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（容器内 gcc 13.3 / gdb 15.1）
# 说明: 每个崩溃在自己子目录里跑（默认 core_pattern=core 会按 cwd 落盘，
#       分目录天然避免三份 core 互相覆盖）；all 不自动 clean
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
    # demo_null/demo_uninit 会收到 -Wall 的"未初始化"警告、demo_stack 会有
    # 无限递归警告 —— 那正是本实验的教学点之一：编译器早就说过了
    mkdir -p build
    gcc -g -O0 -Wall -Wextra -o build/demo_null   demo_null.c
    gcc -g -O0 -Wall -Wextra -o build/demo_stack  demo_stack.c
    gcc -g -O0 -Wall -Wextra -o build/demo_uninit demo_uninit.c
}

do_crash() {
    build_all
    step "crash" "三个程序各自真实崩溃，各自在子目录落一份 core"
    ulimit -c unlimited
    local d rc
    for d in demo_null demo_stack demo_uninit; do
        mkdir -p "cores/$d" && rm -f "cores/$d/core"
        rc=0
        ( cd "cores/$d" && "../../build/$d" ) || rc=$?
        [ "$rc" -eq 139 ] || die "$d 期望退出码 139（SIGSEGV），实际 $rc"
        [ -s "cores/$d/core" ] || die "$d 的 core 没落盘"
        ok "$d：exit 139，core 落盘 cores/$d/core（$(du -h "cores/$d/core" | cut -f1)）"
    done
}

assert_line() {  # assert_line <文件> <grep 模式> <四要素名> <demo 名>
    grep -q "$2" "$1" || die "$4 断案失败：$3 没取到（缺 $2）"
}

do_analyze() {
    build_all
    step "analyze" "一条 gdb -batch 命令链提四要素：信号 / 崩溃函数 / 源码行 / 关键变量"
    mkdir -p "$LOGS"

    gdb -q -batch -ex bt -ex 'info args' -ex 'info registers pc' \
        -ex 'info symbol $pc' -ex 'list' \
        build/demo_null cores/demo_null/core | tee "$LOGS/analyze_null.txt" | sed -n '1,12p'
    assert_line "$LOGS/analyze_null.txt" "signal SIGSEGV"  "信号"     demo_null
    assert_line "$LOGS/analyze_null.txt" "in set_flag (flag=0x0)" "崩溃函数" demo_null
    assert_line "$LOGS/analyze_null.txt" "demo_null.c:5"   "源码行"   demo_null
    assert_line "$LOGS/analyze_null.txt" "flag = 0x0"      "关键变量" demo_null
    ok "demo_null 四要素齐：SIGSEGV / set_flag / demo_null.c:5 / flag=0x0"

    gdb -q -batch -ex 'bt 6' -ex 'frame 1' -ex 'info args' \
        build/demo_stack cores/demo_stack/core | tee "$LOGS/analyze_stack.txt" | sed -n '1,10p'
    assert_line "$LOGS/analyze_stack.txt" "signal SIGSEGV"  "信号"     demo_stack
    assert_line "$LOGS/analyze_stack.txt" "in recurse (n="   "崩溃函数" demo_stack
    assert_line "$LOGS/analyze_stack.txt" "demo_stack.c:6"  "源码行"   demo_stack
    assert_line "$LOGS/analyze_stack.txt" "n = [0-9][0-9]*" "关键变量" demo_stack
    ok "demo_stack 四要素齐：SIGSEGV / recurse / demo_stack.c:6 / n=崩溃时深度"
    note "#0 帧的参数读不出（栈已耗尽到守护页）——退一层到 #1 才能拿到 n"

    gdb -q -batch -ex bt -ex 'info args' \
        build/demo_uninit cores/demo_uninit/core | tee "$LOGS/analyze_uninit.txt" | sed -n '1,10p'
    assert_line "$LOGS/analyze_uninit.txt" "signal SIGSEGV" "信号"     demo_uninit
    assert_line "$LOGS/analyze_uninit.txt" "in touch (p="     "崩溃函数" demo_uninit
    assert_line "$LOGS/analyze_uninit.txt" "demo_uninit.c:4" "源码行"  demo_uninit
    assert_line "$LOGS/analyze_uninit.txt" "p = 0x"         "关键变量" demo_uninit
    ok "demo_uninit 四要素齐：SIGSEGV / touch / demo_uninit.c:4 / p=栈上遗留值"
    note "三个 core 各一条命令链 —— 六类命令的完整清单见同目录 cheatsheet.md"
}

do_clean() {
    step "clean" "删除产物 —— 容器与宿主机不留实验残留"
    rm -rf build cores "$LOGS"
    ok "已清理（源码/脚本/cheatsheet 保留，重跑 ./run.sh 即可重来）"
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
