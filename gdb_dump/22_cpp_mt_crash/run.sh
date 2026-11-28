#!/usr/bin/env bash
# =============================================================================
# 22 · C++ 线程崩溃 —— std::thread 的终止链与 joinable 陷阱
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（g++ 13.3, -pthread）
# 说明: case A worker 抛异常无人 catch → 线程边界 std::terminate → abort；
#       bt = 完整终止链（__cxa_throw 紧邻业务行）+ 底部 std::thread 启动链
#       case B joinable 线程被析构 → ~thread() 里 terminate
#       （bt: ~thread → 析构业务行；stderr: terminate called without
#        an active exception）
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
note() { echo "  ⚠️  $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

IMAGE="gdb-lab:ubuntu24"
LOGS=logs
BIN=build/cpp_mt_crash

if ! command -v gdb >/dev/null 2>&1; then
    command -v docker >/dev/null 2>&1 || die "需要 docker（本仓库用 OrbStack）"
    docker image inspect "$IMAGE" >/dev/null 2>&1 \
        || die "缺镜像 $IMAGE —— 构建步骤见 docs/gdb-core-dump.md 的「环境配置」"
    step "enter-container" "宿主机没有 gdb —— 送进 $IMAGE 执行"
    exec docker run --rm -v "$PWD":/work -w /work --ulimit core=-1 "$IMAGE" \
        bash ./run.sh "$@"
fi

build_all() {
    mkdir -p build "$LOGS"
    g++ -g -O0 -Wall -Wextra -pthread -o "$BIN" cpp_mt_crash.cpp
}

# gdb 前导里去掉 New-LWP/线程库噪声，保留终止信号行与 bt 本体
show_bt() { sed -n '/^Program terminated/,$p' "$1" | sed 's/^/  │ /'; }

do_crash() {
    build_all
    step "crash" "两 case 各自真实崩溃：线程边界 terminate(134) / joinable 析构(134)"
    ulimit -c unlimited
    rm -rf cores && mkdir -p cores/a cores/b

    step "crash-a" "case A：worker 抛异常无人捕获 → std::terminate → abort"
    local rc=0
    (cd cores/a && ../../build/cpp_mt_crash a >a_stderr.log 2>&1) || rc=$?
    [ "$rc" -eq 134 ] || die "case A 期望 134（SIGABRT），实际 $rc"
    [ -s cores/a/core ] || die "case A 的 core 没落盘"
    ok "A：exit 134，core 落盘（$(du -h cores/a/core | cut -f1)，全线程快照）"
    grep -qF "terminate called after throwing an instance of 'std::runtime_error'" \
        cores/a/a_stderr.log || die "A 的 stderr 没有 terminate 横幅"
    grep -qF "worker boom #3" cores/a/a_stderr.log \
        || die "A 的 what() 没有独特标记 worker boom #3"
    ok "A stderr：what() 是抛出的那个异常（worker boom #3: order=42）——异常遗言随横幅落在 stderr"
    echo "  ---- case A 程序自述与 terminate 消息（stderr 原文） ----"
    sed 's/^/  │ /' cores/a/a_stderr.log

    step "crash-b" "case B：joinable 线程被析构 → \"terminate called without an active exception\""
    rc=0
    (cd cores/b && ../../build/cpp_mt_crash b >b_stderr.log 2>&1) || rc=$?
    [ "$rc" -eq 134 ] || die "case B 期望 134（SIGABRT），实际 $rc"
    [ -s cores/b/core ] || die "case B 的 core 没落盘"
    ok "B：exit 134，core 落盘（$(du -h cores/b/core | cut -f1)）"
    grep -qF "terminate called without an active exception" cores/b/b_stderr.log \
        || die "B 的 stderr 横幅不是 terminate called without an active exception"
    ok "B stderr 横幅：terminate called without an active exception（析构时没有异常在飞）"
    echo "  ---- case B 程序自述与 terminate 消息（stderr 原文） ----"
    sed 's/^/  │ /' cores/b/b_stderr.log
}

do_analyze() {
    build_all
    mkdir -p "$LOGS"

    step "bt-a" "case A：terminate 链 bt —— 链在肇事 worker 栈上，底部挂着启动链"
    gdb -q -batch -ex 'bt' "$BIN" cores/a/core 2>/dev/null | tee "$LOGS/bt_a.txt" >/dev/null
    show_bt "$LOGS/bt_a.txt"
    grep -q "__cxa_throw" "$LOGS/bt_a.txt" \
        || die "A 的 bt 没有 __cxa_throw（terminate 不在 throw 点？）"
    grep -q "boom_worker.*cpp_mt_crash.cpp:41" "$LOGS/bt_a.txt" \
        || die "A 的 bt 没有业务 throw 行（boom_worker :41）"
    grep -q "std_thread.h" "$LOGS/bt_a.txt" \
        || die "A 的 bt 没有 std::thread 启动链帧（std_thread.h）"
    grep -q "start_thread" "$LOGS/bt_a.txt" \
        || die "A 的 bt 没有 pthread 启动帧（start_thread）"
    ok "A：terminate 与 __cxa_throw 相邻、boom_worker(:41) 在场——栈未展开，同项目 15 的链形"
    local entry
    entry=$(awk '/std_thread.h:244/{seen=1; next} seen && /\?\? \(\) from/{print; exit}' "$LOGS/bt_a.txt")
    [ -n "$entry" ] || die "A 的 bt 认不出 _M_run 下方的 libstdc++ 启动入口帧（??）"
    ok "std::thread 启动入口：$entry"
    note "该帧即 std::execute_native_thread_routine——libstdc++ 不导出它的符号，gdb 显示 ??；"
    note "它夹在 _M_run(std_thread.h:244) 与 start_thread 之间，身份由调用链唯一确定"

    step "all-bt-a" "case A：thread apply all bt —— 哪条线程驮着 terminate 链"
    # 深度取 9：认链要看到 #7 __cxa_throw 与 #8 业务行（bt 4 会截掉它们）
    gdb -q -batch -ex 'thread apply all bt 9' "$BIN" cores/a/core 2>/dev/null \
        | tee "$LOGS/all_bt.txt" >/dev/null
    grep -E '^Thread|cpp_mt_crash.cpp:|__pthread_clockjoin_ex' \
        "$LOGS/all_bt.txt" | sed 's/^/  │ /'
    local guilty_a
    guilty_a=$(awk '/^Thread/{t=$0} /__cxa_throw/{print t; exit}' "$LOGS/all_bt.txt")
    [ -n "$guilty_a" ] || die "all_bt 认不出 terminate 链所在线程"
    echo "$guilty_a" | grep -q "LWP" || die "认线程只认 LWP 号（输出里没有 LWP）"
    ok "terminate 链长在：$guilty_a —— 抛异常的 worker（认 LWP 号，不认 Thread 序号）"
    grep -q "normal_worker (id=1) at cpp_mt_crash.cpp:28" "$LOGS/all_bt.txt" \
        && grep -q "normal_worker (id=2) at cpp_mt_crash.cpp:28" "$LOGS/all_bt.txt" \
        || die "对照缺失：两个正常 worker 的帧不在 all_bt"
    grep -q "__pthread_clockjoin_ex" "$LOGS/all_bt.txt" \
        || die "对照缺失：主线程的 join 等待帧不在 all_bt"
    ok "对照（路过型）：2 个正常 worker 定格在 usleep(:28)，主线程停在 join 的 futex 等待"

    step "bt-b" "case B：~thread 析构链 bt —— terminate 长在析构线程的栈上"
    gdb -q -batch -ex 'bt' "$BIN" cores/b/core 2>/dev/null | tee "$LOGS/bt_b.txt" >/dev/null
    show_bt "$LOGS/bt_b.txt"
    grep -q "~thread" "$LOGS/bt_b.txt" \
        || die "B 的 bt 没有 std::thread::~thread 析构帧"
    grep -q "std_thread.h:173" "$LOGS/bt_b.txt" \
        || die "B 的 bt 没有 joinable 检查行（std_thread.h:173）"
    grep -q "launch_and_forget.*cpp_mt_crash.cpp:81" "$LOGS/bt_b.txt" \
        || die "B 的 bt 没有析构业务行（launch_and_forget :75）"
    ok "B：~thread(std_thread.h:173) → launch_and_forget(:81)——没有异常在飞，栈从未展开，帧全在"

    step "all-bt-b" "case B 全景：terminate 链在主线程，sleeper 只是路过"
    local tmpb="$LOGS/.b_all.tmp"
    gdb -q -batch -ex 'thread apply all bt 9' "$BIN" cores/b/core 2>/dev/null >"$tmpb"
    cat "$tmpb" >>"$LOGS/all_bt.txt"
    echo "  ==== all_bt.txt 已追加 case B 全景（两案存档同一文件） ===="
    grep -E '^Thread|cpp_mt_crash.cpp:|~thread' "$tmpb" | sed 's/^/  │ /'
    local guilty_b
    guilty_b=$(awk '/^Thread/{t=$0} /~thread/{print t; exit}' "$tmpb")
    [ -n "$guilty_b" ] || die "case B 的 terminate 链认不出所在线程"
    ok "terminate 链长在：$guilty_b —— 析构者（主线程）自己，不在 sleeper 上"
    grep -q "sleeper_worker (id=2) at cpp_mt_crash.cpp:64" "$tmpb" \
        || die "对照缺失：sleeper 的业务帧不在 all_bt"
    ok "对照（路过型）：sleeper 定格在 usleep(:64)——abort 是进程级死亡，它也陪葬在快照里"
    rm -f "$tmpb"

    step "verdict" "终止链结构对照：项目 21 vs 本案 A/B"
    {
        echo "项目 21（SIGSEGV）：* 停在肇事线程，bt 顶就是案发行；其余线程停在等待原语 = 清白证据"
        echo "本案 A（SIGABRT）：* 停在肇事 worker，bt 顶是投递帧（pthread_kill/raise），"
        echo "  案发行(:41)在链中部；#8-#16 挂着 std::thread 启动链——这帧栈属于一条 std::thread 的身份证明"
        echo "本案 B（SIGABRT）：* 停在主线程（析构者），~thread(:173) → 析构行(:75)；"
        echo "  没有异常在飞（without an active exception），线程边界规则与 joinable 纪律各占一案"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "对照结论落盘 logs/verdict.txt"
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
