#!/usr/bin/env bash
# =============================================================================
# 20 · noexcept 与栈展开 —— terminate 的另外两个入口：违规直停与双重异常
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（g++ 13.3）
# 说明: case A 异常试图逃出 noexcept 帧 → __cxa_call_terminate → abort；
#       case B 栈展开途中析构再抛（双重异常）→ abort；两案栈帧均完整保留
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
note() { echo "  ⚠️  $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

IMAGE="gdb-lab:ubuntu24"
LOGS=logs
BIN=build/noexcept_unwind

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
    # 保留 -Wterminate 警告：g++ 在编译期就预告 case B 的析构 throw 必然 terminate
    g++ -g -O0 -Wall -Wextra -o "$BIN" noexcept_unwind.cpp 2>&1 | tee "$LOGS/compile_warn.txt"
}

do_crash() {
    build_all
    step "crash" "两 case 各自真实崩溃：noexcept 违反(134) / 展开途中析构再抛(134)"
    grep -q "Wterminate" "$LOGS/compile_warn.txt" \
        && ok "编译期预告：g++ -Wterminate 已警告 case B 析构里的 throw 必然 terminate" \
        || note "未见 -Wterminate 警告（编译器版本差异？）"
    ulimit -c unlimited
    rm -rf cores && mkdir -p cores/a cores/b

    step "crash-a" "case A：异常试图逃出 noexcept 帧 → 直达 terminate"
    local rc=0
    (cd cores/a && ../../build/noexcept_unwind a >a_stderr.log 2>&1) || rc=$?
    [ "$rc" -eq 134 ] || die "case A 期望 134（SIGABRT），实际 $rc"
    [ -s cores/a/core ] || die "case A 的 core 没落盘"
    ok "A：exit 134，core 落盘"
    grep -qF "terminate called after throwing an instance of 'std::runtime_error'" \
        cores/a/a_stderr.log || die "A 的 stderr 没有 terminate 横幅"
    grep -qF "what():  boom from helper" cores/a/a_stderr.log \
        || die "A 的 what() 不是抛出的那个异常"
    ok "A stderr：what() 打印的是抛出的异常本体（boom from helper）"
    echo "  ---- case A 程序自述与 terminate 消息（stderr 原文） ----"
    sed 's/^/  │ /' cores/a/a_stderr.log

    step "crash-b" "case B：栈展开途中析构再抛 → 双重异常 → terminate"
    rc=0
    (cd cores/b && ../../build/noexcept_unwind b >b_stderr.log 2>&1) || rc=$?
    [ "$rc" -eq 134 ] || die "case B 期望 134（SIGABRT），实际 $rc"
    [ -s cores/b/core ] || die "case B 的 core 没落盘"
    ok "B：exit 134，core 落盘（catch 齐全也拦不住双重异常）"
    grep -qF "terminate called after throwing an instance of 'std::runtime_error'" \
        cores/b/b_stderr.log || die "B 的 stderr 没有 terminate 横幅"
    grep -qF "what():  second boom during unwinding" cores/b/b_stderr.log \
        || die "B 的 what() 不是第二个异常（实测应打印展开途中再抛的异常）"
    if grep -qF "what():  first boom" cores/b/b_stderr.log; then
        die "意外：B 打印了第一个异常的 what()（与实测不符，更新断言与 README）"
    fi
    ok "B stderr 实测：what() 打印的是第二个异常（second boom during unwinding），不是 first boom"
    echo "  ---- case B 程序自述与 terminate 消息（stderr 原文） ----"
    sed 's/^/  │ /' cores/b/b_stderr.log
}

do_analyze() {
    build_all
    step "analyzeA" "case A 的 bt：terminate 链 + noexcept 帧 + 栈未展开证据"
    gdb -q -batch \
        -ex 'bt 16' \
        -ex 'frame function stage_a_run' \
        -ex 'info locals' \
        -ex 'info args' \
        "$BIN" cores/a/core | tee "$LOGS/bt_a.txt" | sed 's/^/  │ /'
    grep -q "__cxa_call_terminate" "$LOGS/bt_a.txt" \
        || die "bt 里没有 __cxa_call_terminate（noexcept 违反的专属入口）"
    grep -q "terminate\|abort" "$LOGS/bt_a.txt" || die "bt 里没有 terminate/abort"
    grep -q "cleanup ()" "$LOGS/bt_a.txt" || die "bt 里没有 noexcept 函数帧（cleanup）"
    grep -q "stage_a_run" "$LOGS/bt_a.txt" || die "调用方帧不在 bt 里——栈未展开证据缺失"
    grep -q "checkpoint = 42" "$LOGS/bt_a.txt" || die "调用方局部变量不可读（checkpoint 应=42）"
    ok "A：noexcept 帧 cleanup 与 terminate 链同框；调用方 stage_a_run 在场且 checkpoint=42 仍可读——栈未展开"

    step "disasm" "反汇编 cleanup：暗桩不在指令流里，在哪？"
    gdb -q -batch -ex 'disassemble cleanup' "$BIN" | tee "$LOGS/disasm_a.txt" | sed 's/^/  │ /'
    grep -q "helper_that_throws" "$LOGS/disasm_a.txt" || die "反汇编里没有对 helper 的调用"
    if grep -qi "terminate" "$LOGS/disasm_a.txt"; then
        die "预期函数体内无 terminate 调用（暗桩在展开表），实测有——更新断言与 README"
    fi
    ok "实测：函数体 5 条指令无 terminate——拦截发生在展开表（LSDA），bt 的 __cxa_call_terminate ← __gxx_personality_v0 就是触发现场"

    step "analyzeB" "case B 的 bt：最初异常的 throw 帧 + 展开途中析构再抛帧（双重异常现场）"
    gdb -q -batch \
        -ex 'bt 16' \
        -ex 'frame function work' \
        -ex 'p g' \
        -ex 'down' \
        -ex 'p this->name' \
        "$BIN" cores/b/core | tee "$LOGS/bt_b.txt" | sed 's/^/  │ /'
    grep -q "~Guard" "$LOGS/bt_b.txt" || die "bt 里没有析构再抛帧（~Guard）"
    grep -q "work ()" "$LOGS/bt_b.txt" || die "bt 里没有最初异常的 throw 帧（work）"
    grep -qF "noexcept_unwind.cpp:49" "$LOGS/bt_b.txt" \
        || die "~Guard 帧没落在再抛行 :49"
    grep -qF "noexcept_unwind.cpp:58" "$LOGS/bt_b.txt" \
        || die "work 帧没落在首抛语句的返回地址侧 :58"
    grep -q 'name = 0x.*"resource"' "$LOGS/bt_b.txt" \
        || die "work 帧上的 Guard 对象 g 读不到（栈展开中途帧应原封保留）"
    grep -q '"resource"' "$LOGS/bt_b.txt" \
        || die "~Guard 帧上 this->name 读不到"
    ok "B：#11 ~Guard(:49 再抛) 与 #12 work(:58 首抛侧) 同框——双重异常现场；work 与 ~Guard 两帧各自读到同一个 Guard"

    step "verdict" "与项目 15 的差异对照（bt 帧深度与回溯起点）"
    {
        echo "15 未捕获异常：terminate → __cxa_throw → 业务 throw 帧（两帧相邻，链最短）"
        echo "   两阶段协议把全栈找完才确认无人接住；stderr 打印的是抛出的那个异常"
        echo "20A noexcept 违反：__cxa_throw → _Unwind_RaiseException → __gxx_personality_v0 → __cxa_call_terminate → terminate"
        echo "   第一阶段走到 noexcept 帧就掉头进 terminate（链多 3 环）；栈未展开，调用方帧完整保留"
        echo "20B 展开途中析构再抛：同一长链，bt 同框 work(:58 首抛) 与 ~Guard(:49 再抛)——双重异常现场"
        echo "   析构隐式 noexcept 拦下第二个异常；stderr 打印的是第二个异常的 what()（实测）"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "差异对照落盘 logs/verdict.txt"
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
