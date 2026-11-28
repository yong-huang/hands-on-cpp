#!/usr/bin/env bash
# =============================================================================
# 19 · 智能指针误用 —— 所有权误解的两种死法：operator delete 帧链与 get() 逃逸
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（g++ 13.3）
# 说明: 两案 —— A 两个 unique_ptr 接管同一裸指针 → double delete → glibc
#       tcache 检测 → SIGABRT(134)；B shared_ptr.get() 裸指针逃逸 → reset 后
#       继续用 → 256KB 大块 delete 即 munmap → 确定性 SIGSEGV(139)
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
    g++ -g -O0 -Wall -Wextra -o build/smart_ptr_crash smart_ptr_crash.cpp
}

do_crash() {
    build_all
    step "crash" "两案各自真实崩溃：双重所有权 double delete(134) / get() 逃逸(139)"
    ulimit -c unlimited
    rm -rf cores/* && mkdir -p cores/ddel cores/escape

    local rc=0
    (cd cores/ddel && ../../build/smart_ptr_crash a >ddel_stderr.log 2>&1) || rc=$?
    [ "$rc" -eq 134 ] || die "case A 期望 134（SIGABRT），实际 $rc"
    [ -s cores/ddel/core ] || die "case A 的 core 没落盘"
    ok "ddel：exit 134，core 落盘"
    grep -q "double free detected in tcache 2" cores/ddel/ddel_stderr.log \
        || die "stderr 没有 glibc double free 检测消息"
    ok "stderr 横幅：free(): double free detected in tcache 2（glibc tcache key 检测）"
    [ "$(grep -c '~Widget(' cores/ddel/ddel_stderr.log)" -eq 2 ] \
        || die "~Widget 析构自述应出现 2 次（同一对象被析构两回）"
    echo "  ---- 程序自述与 glibc 消息（stderr 原文） ----"
    sed 's/^/  │ /' cores/ddel/ddel_stderr.log
    note "第二个 ~Widget 的 tag 已乱码：第一次 delete 把块挂进 tcache，前 16 字节被元数据覆盖"

    rc=0; (cd cores/escape && ../../build/smart_ptr_crash b >escape_stderr.log 2>&1) || rc=$?
    [ "$rc" -eq 139 ] || die "case B 期望 139（SIGSEGV），实际 $rc"
    [ -s cores/escape/core ] || die "case B 的 core 没落盘"
    ok "escape：exit 139，core 落盘"
    echo "  ---- 程序自述（崩前） ----"
    sed 's/^/  │ /' cores/escape/escape_stderr.log
}

do_analyze() {
    build_all
    mkdir -p "$LOGS"

    step "analyzeA" "case A：bt 全链 —— 同一条 glibc 检测链，中间多出 C++ 所有权帧"
    gdb -q -batch -ex 'bt 12' build/smart_ptr_crash cores/ddel/core \
        | tee "$LOGS/bt_a.txt" >/dev/null
    grep -E '^#([3-9]|1[01]) ' "$LOGS/bt_a.txt" | sed 's/^/  │ /'
    grep -q "double free detected in tcache 2" "$LOGS/bt_a.txt" \
        || die "bt #5 参数栏没有 glibc 消息（消息与现场同源）"
    grep -q "default_delete<Widget>::operator()" "$LOGS/bt_a.txt" \
        || die "bt 里没有 default_delete 帧（C++ delete 现场）"
    grep -q "~unique_ptr" "$LOGS/bt_a.txt" || die "bt 里没有 ~unique_ptr 析构帧"
    grep -q "smart_ptr_crash.cpp" "$LOGS/bt_a.txt" || die "bt 里没有业务行"
    local line
    line=$(grep -oE "smart_ptr_crash.cpp:[0-9]+" "$LOGS/bt_a.txt" | head -1)
    ok "业务回溯：$line —— 作用域收尾行（隐式析构就在这行展开，bt 看得见）"

    gdb -q -batch -ex 'frame 10' -ex 'info locals' -ex 'x/4gx raw' \
        build/smart_ptr_crash cores/ddel/core \
        | tee -a "$LOGS/bt_a.txt" | tail -7 | sed 's/^/  │ /'
    local raw_a get_a
    raw_a=$(grep -oE '^raw = 0x[0-9a-f]+' "$LOGS/bt_a.txt" | grep -oE '0x[0-9a-f]+$')
    get_a=$(grep -oE 'get\(\) = 0x[0-9a-f]+' "$LOGS/bt_a.txt" | head -1 | grep -oE '0x[0-9a-f]+$')
    [ -n "$raw_a" ] && [ -n "$get_a" ] || die "frame 10 没取到 raw / a 的指针"
    [ "$raw_a" = "$get_a" ] || die "a.get() 与 raw 不同址——与双重所有权案情不符"
    ok "三证同址：raw 与 a.get() 都是 $raw_a（b.get() 已清零——它先析构且'成功'过一次）"
    ok "x/4gx raw：前 16 字节是 tcache next（safe-linking 保护值）+ key 随机值——块已入库"

    step "compare" "C/C++ 帧链对照：项目 10 的 C free 链 vs 本案的 C++ delete 链"
    {
        echo "同一条 glibc 检测链（自顶向下）：malloc_printerr → _int_free → __GI___libc_free → abort"
        echo "C 版（项目 10）df_test.c:11  ：main 直接 free，free 之上就是业务行"
        echo "C++ 版（本案）：业务行 ← ~unique_ptr ← default_delete::operator() ← free"
        echo "C++ 特征帧识别：operator new/delete、default_delete/unique_ptr 模板帧、"
        echo "                __cxa_*（异常）、_M_invoke（std::function）、shared_ptr 控制块帧"
        echo "sized deallocation：编译器按 sizeof(Widget)=0x14 生成 operator delete(void*, size_t)"
        echo "                调用（objdump 可见 mov x1,#0x14 + bl @plt），但 libstdc++ 内部"
        echo "                是对 free 的尾调用——abort 时栈上没有它的独立帧"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "帧链对照落盘 logs/verdict.txt"

    step "analyzeB" "case B：bt 定位裸指针使用行 + info proc mappings 对账地址已 unmap"
    gdb -q -batch -ex 'bt 3' -ex 'print raw' -ex 'x/16gx raw' -ex 'info proc mappings' \
        build/smart_ptr_crash cores/escape/core 2>&1 | tee "$LOGS/bt_b.txt" >/dev/null
    grep -E '^#0 |^#1 |^67[[:space:]]|\$1 = \(HeavyWidget|Cannot access memory' \
        "$LOGS/bt_b.txt" | sed 's/^/  │ /'
    grep -q "case_b_get_escape" "$LOGS/bt_b.txt" || die "bt 里没有 case B 业务帧"
    grep -q "smart_ptr_crash.cpp" "$LOGS/bt_b.txt" || die "bt 里没有业务行"
    grep -q "Cannot access memory at address" "$LOGS/bt_b.txt" \
        || die "x/16gx 没报 Cannot access——页应该已 munmap"
    ok "x/16gx raw 报 Cannot access memory——悬垂地址连第一个 8 字节都读不到"

    local raw_b log_b
    raw_b=$(grep -oE '\(HeavyWidget \*\) 0x[0-9a-f]+' "$LOGS/bt_b.txt" | head -1 | grep -oE '0x[0-9a-f]+$')
    log_b=$(grep -oE 'raw = 0x[0-9a-f]+' cores/escape/escape_stderr.log | head -1 | grep -oE '0x[0-9a-f]+$')
    [ -n "$raw_b" ] && [ "$raw_b" = "$log_b" ] \
        || die "core 里的 raw 与程序自述地址不一致"
    ok "core 的 raw = $raw_b，与崩前自述一致"

    local inmap=""
    while read -r s e; do
        local si=$(( 16#${s#0x} )) ei=$(( 16#${e#0x} )) r=$(( 16#${raw_b#0x} ))
        if [ "$r" -ge "$si" ] && [ "$r" -lt "$ei" ]; then inmap="$s-$e"; break; fi
    done < <(awk '/Start Addr/{f=1;next} f && NF>=2 && $1 ~ /^0x/ {print $1, $2}' "$LOGS/bt_b.txt")
    [ -z "$inmap" ] || die "raw 的地址仍在映射区间 $inmap —— 与 munmap 取证不符"
    ok "info proc mappings 对账：$raw_b 不在任何映射区间——256KB 页已整段归还内核"

    step "verdict" "两种死法一句话总结"
    {
        echo "case A：所有权写两遍 → 析构两遍 → operator delete 同址两遍 → glibc 拦截 abort(134)"
        echo "case B：所有权留在智能指针、裸指针逃出去 → reset 后裸指针悬垂 → 读已 munmap 的页(139)"
        echo "共同根因：所有权模型被误解——unique_ptr 独占、get() 只借不存、释放权归所有者"
    } | tee -a "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "总结落盘 logs/verdict.txt"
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
