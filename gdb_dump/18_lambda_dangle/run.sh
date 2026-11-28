#!/usr/bin/env bash
# =============================================================================
# 18 · lambda 捕获悬垂 —— 闭包比被捕获者活得久
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（g++ 13.3）
# 说明: case A 按引用捕获堆对象、delete 后延迟调用 → SIGSEGV（bt 经 _M_invoke）；
#       case B 调用空 std::function → bad_function_call → terminate → SIGABRT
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

# 0x 前缀地址去前导零（映射表里打印的是最短形式，先归一再比对）
norm_addr() { printf '0x%x' "$(( 16#${1#0x} ))"; }

# 地址是否落在映射表的某个区间内（映射表只给起止边界，含边界判断要自己算）
# 用法: addr_in_mappings <地址> ；读 $LOGS/mappings.txt
addr_in_mappings() {
    local val=$(( 16#${1#0x} )) s e
    while read -r s e _; do
        [ -z "${s:-}" ] && continue
        case "$s" in 0x*) ;; *) continue ;; esac
        if [ "$val" -ge "$(( 16#${s#0x} ))" ] && [ "$val" -lt "$(( 16#${e#0x} ))" ]; then
            return 0
        fi
    done < <(grep -oE '^[[:space:]]+0x[0-9a-f]+[[:space:]]+0x[0-9a-f]+' "$MAPPINGS")
    return 1
}

build_all() {
    mkdir -p build
    g++ -g -O0 -Wall -Wextra -o build/lambda_dangle lambda_dangle.cpp
}

do_crash() {
    build_all
    step "crash" "两个 case 真实崩溃生成 core（引用悬垂 SIGSEGV / 空 function SIGABRT）"
    ulimit -c unlimited
    mkdir -p cores "$LOGS" && rm -rf cores/* "$LOGS"/*
    mkdir -p cores/ref cores/empty

    local rc=0
    # ---- case A：按引用捕获堆对象，delete 后延迟调用 → SIGSEGV ----
    (cd cores/ref && ../../build/lambda_dangle ref >ref_stderr.log 2>&1) || rc=$?
    [ "$rc" -eq 139 ] || die "ref 期望 139（SIGSEGV），实际 $rc"
    [ -s cores/ref/core ] || die "ref 的 core 没落盘"
    ok "ref：exit 139（写已 munmap 的堆页），core 落盘"

    # ---- case B：调用空 std::function → bad_function_call → SIGABRT ----
    rc=0
    (cd cores/empty && ../../build/lambda_dangle empty >empty_stderr.log 2>&1) || rc=$?
    [ "$rc" -eq 134 ] || die "empty 期望 134（SIGABRT），实际 $rc"
    [ -s cores/empty/core ] || die "empty 的 core 没落盘"
    ok "empty：exit 134，core 落盘"
    grep -q "bad_function_call" cores/empty/empty_stderr.log || die "stderr 没有 bad_function_call"
    ok "stderr 横幅：$(grep -oE 'terminate.*' cores/empty/empty_stderr.log | head -1)"

    echo "  ---- 两个 case 的程序自述（stderr 原文） ----"
    sed 's/^/  │ /' cores/ref/ref_stderr.log
    sed 's/^/  │ /' cores/empty/empty_stderr.log
}

do_analyze() {
    build_all
    mkdir -p "$LOGS"

    step "analyzeA" "case A：bt 穿过 _M_invoke 模板帧 —— 回调链的读法"
    gdb -q -batch -ex 'bt 8' \
        build/lambda_dangle cores/ref/core | tee "$LOGS/bt_ref.txt" | sed -n '1,20p' | sed 's/^/  │ /'
    grep -q "_M_invoke" "$LOGS/bt_ref.txt" || die "case A bt 里没有 _M_invoke 模板帧"
    grep -q "lambda_dangle.cpp" "$LOGS/bt_ref.txt" || die "case A bt 里没有业务行"
    grep -q "case_ref () at lambda_dangle.cpp" "$LOGS/bt_ref.txt" || die "case A bt 里没有回调调用点 case_ref"
    local crash_line call_line
    crash_line=$(grep -oE "lambda_dangle.cpp:[0-9]+" "$LOGS/bt_ref.txt" | head -1)
    call_line=$(grep -oE "case_ref \(\) at lambda_dangle.cpp:[0-9]+" "$LOGS/bt_ref.txt" | grep -oE "[0-9]+$")
    ok "bt 链：#0 lambda 体（$crash_line 写入行）→ #3 _M_invoke 跳板 → #5 case_ref（:$call_line 调用行）"
    note "_M_invoke 是 std::function 的类型擦除跳板——bt 里见到它 = 这是经回调的间接调用"

    step "dangling" "悬垂对账：闭包成员 = si_addr = p &node，映射区间查无此页"
    local pointee closure member siaddr pc
    pointee=$(gdb -q -batch -ex 'frame 0' -ex 'p &node' \
        build/lambda_dangle cores/ref/core | grep -F '(BigNode *)' | grep -oE '0x[0-9a-f]+' | head -1)
    closure=$(grep -oE '__closure=0x[0-9a-f]+' "$LOGS/bt_ref.txt" | head -1 | cut -d= -f2)
    [ -n "$pointee" ] || die "p &node 没取到悬垂地址"
    [ -n "$closure" ] || die "bt 里没取到闭包地址 __closure"
    member=$(gdb -q -batch -ex "frame 0" -ex "x/1gx $closure" -ex "p/x \$_siginfo._sifields._sigfault.si_addr" \
        build/lambda_dangle cores/ref/core | tee "$LOGS/dangling.txt" | grep -E "^0x[0-9a-f]+:" | awk '{print $2}' | head -1)
    siaddr=$(grep -oE '[$]1 = 0x[0-9a-f]+' "$LOGS/dangling.txt" | grep -oE '0x[0-9a-f]+' | head -1)
    [ -n "$member" ] || die "x/1gx 没读到闭包成员"
    [ -n "$siaddr" ] || die "没读到 SIGSEGV 的 si_addr"
    echo "  │ 闭包成员（x/1gx $closure）＝ $(norm_addr "$member")"
    echo "  │ SIGSEGV 故障地址 si_addr ＝ $(norm_addr "$siaddr")"
    echo "  │ p &node（悬垂引用本身）　　＝ $pointee"
    [ "$(norm_addr "$member")" = "$(norm_addr "$pointee")" ] || die "闭包成员 ≠ 悬垂地址"
    [ "$(norm_addr "$siaddr")" = "$(norm_addr "$pointee")" ] || die "si_addr ≠ 悬垂地址"
    ok "三方同址：闭包里存的就是悬垂堆指针（引用捕获 = 一层间接）"

    MAPPINGS="$LOGS/mappings.txt"
    gdb -q -batch -ex 'info proc mappings' \
        build/lambda_dangle cores/ref/core >"$MAPPINGS" 2>&1
    if addr_in_mappings "$pointee"; then
        die "悬垂地址竟还在映射区间里 —— 取证设计失效"
    fi
    ok "对账：$pointee 不在任何映射区间（delete → munmap，页已归还 OS）"
    pc=$(grep -oE '^#0  +0x[0-9a-f]+' "$LOGS/bt_ref.txt" | head -1 | grep -oE '0x[0-9a-f]+')
    [ -n "$pc" ] || die "bt 里没取到崩溃 PC"
    addr_in_mappings "$pc" \
        || die "正对照失效：崩溃 PC 应落在代码段映射区间里"
    ok "正对照：崩溃 PC（代码段）在同一张映射表的区间里找得到 —— 尺子有效，查无此页是真没了"

    step "analyzeB" "case B：terminate 链 —— bad_function_call 从空 function 起飞"
    gdb -q -batch -ex 'bt 12' \
        build/lambda_dangle cores/empty/core | tee "$LOGS/bt_empty.txt" | sed -n '1,20p' | sed 's/^/  │ /'
    grep -q "std::terminate\|__GI_abort" "$LOGS/bt_empty.txt" || die "case B bt 里没有 terminate/abort"
    grep -q "__cxa_throw" "$LOGS/bt_empty.txt" || die "case B bt 里没有 __cxa_throw"
    grep -q "__throw_bad_function_call" "$LOGS/bt_empty.txt" || die "case B bt 里没有 __throw_bad_function_call"
    grep -q "case_empty () at lambda_dangle.cpp" "$LOGS/bt_empty.txt" || die "case B bt 里没有空 function 调用行"
    local empty_line
    empty_line=$(grep -oE "case_empty \(\) at lambda_dangle.cpp:[0-9]+" "$LOGS/bt_empty.txt" | head -1)
    ok "case B 业务回溯：$empty_line —— 空 function 的调用行就在 terminate 链上"

    step "verdict" "两案对照与取证差异"
    {
        echo "case A：引用捕获堆对象 → delete 即 munmap → 延迟调用写悬垂页 → SIGSEGV（139）"
        echo "  bt 读法：#0 lambda 体（写入行）→ __invoke×2 → #3 _M_invoke（std::function 跳板）→ function::operator() → case_ref"
        echo "  三方对账：闭包成员 = si_addr = p &node 同一地址；mappings 查无此页（munmap 已归还 OS）"
        echo "case B：空 std::function 调用 → __throw_bad_function_call → terminate → abort → SIGABRT（134）"
        echo "  与项目 15 同一条终止链；差异：throw 点在 libstdc++ 内部，业务帧是『调用行』而非『throw 行』"
        echo "取证差异：值捕获的数据在闭包对象成员里（core 里直接读内容）；引用捕获只有一层间接（闭包成员=指针）"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "两案结论落盘 logs/verdict.txt"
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
