#!/usr/bin/env bash
# =============================================================================
# 27 · C++ 符号断案 —— demangle 与 pretty-printer：读 C++ 现场的四种姿势
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（g++ 13.3 / gdb 15.1 / binutils 2.42）
# 说明: 模板函数审计路径踩空指针 → SIGSEGV 出 core；四种姿势取证：
#       ① bt 拿 mangled 名 → c++filt 翻译，与 gdb info symbol 对账一致
#       ② pretty-printer on/off 对照（std::vector of length… vs _M_impl 裸内部）
#       ③ 关掉 pretty 后按内部字段取证（_M_start/_M_finish/_M_start[0]）
#       ④ set print demangle off/on 的 bt 帧对照（mangled vs demangled）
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
    g++ -g -O0 -Wall -Wextra -o build/cpp_symbols cpp_symbols.cpp
}

do_crash() {
    build_all
    step "crash" "模板函数审计路径踩空指针：SIGSEGV 真实生成 core"
    ulimit -c unlimited
    rm -rf cores/* && mkdir -p cores/audit
    local rc=0
    (cd cores/audit && ../../build/cpp_symbols >audit.log 2>&1) || rc=$?
    [ "$rc" -eq 139 ] || die "cpp_symbols 期望 139（SIGSEGV），实际 $rc"
    [ -s cores/audit/core ] || die "core 没落盘"
    ok "cpp_symbols：exit 139，core 落盘"
    grep -q "快照 3 项" cores/audit/audit.log || die "stdout 没到审计行——崩溃点提前了"
    echo "  ---- 程序自述（stdout 原文） ----"
    sed 's/^/  │ /' cores/audit/audit.log
}

do_analyze() {
    build_all
    [ -s cores/audit/core ] || die "core 缺失——先跑 ./run.sh crash"
    mkdir -p "$LOGS"

    step "bt-compare" "姿势四：set print demangle off/on，同一现场两种帧名"
    gdb -q -batch -ex 'set print demangle off' -ex 'bt 3' \
        build/cpp_symbols cores/audit/core | tee "$LOGS/bt_mangled.txt" >/dev/null
    gdb -q -batch -ex 'bt 3' \
        build/cpp_symbols cores/audit/core | tee "$LOGS/bt_demangled.txt" >/dev/null
    grep -qE "#[01].*in _Z[0-9]" "$LOGS/bt_mangled.txt" \
        || die "mangled bt 里没有 _Z 开头的 C++ 符号帧"
    grep -q "audit_batch<int>" "$LOGS/bt_demangled.txt" \
        || die "demangled bt 里没有 audit_batch<int>"
    ok "mangled 帧：$(grep -oE '_Z[0-9][A-Za-z0-9_]+' "$LOGS/bt_mangled.txt" | head -1)"
    ok "demangled 帧：$(grep -oE 'in [a-zA-Z_][^(]*<[^>]*>' "$LOGS/bt_demangled.txt" | head -1 | sed 's/^in //')"
    note "pretty-printer 与 demangle 独立：mangled bt 里 batch= 依旧显示 std::vector of length…"

    step "demangle" "姿势一：c++filt 翻译 mangled 名，与 gdb 自己的 demangler 对账"
    local mangled
    mangled=$(grep -oE "_Z[0-9][A-Za-z0-9_]+" "$LOGS/bt_mangled.txt" | head -1)
    [ -n "$mangled" ] || die "没提取到 mangled 名"
    local translated
    translated=$(echo "$mangled" | c++filt)
    local pc info_line
    pc=$(grep -oE "#0  0x[0-9a-f]+" "$LOGS/bt_mangled.txt" | head -1 | awk '{print $2}')
    info_line=$(gdb -q -batch -ex "info symbol $pc" \
        build/cpp_symbols cores/audit/core 2>/dev/null | grep "in section .text" | head -1)
    [ -n "$info_line" ] || die "info symbol 没给出符号名"
    {
        echo "== mangled 名（set print demangle off 的 bt #0 帧） =="
        echo "$mangled"
        echo
        echo "== c++filt 翻译 =="
        echo "$translated"
        echo
        echo "== gdb info symbol 同一地址（gdb 侧 demangle 通路） =="
        echo "$info_line"
        echo
        echo "== gdb 默认 demangle 的同一帧（bt_demangled.txt 摘录） =="
        grep "audit_batch<int>" "$LOGS/bt_demangled.txt" | tail -1
        echo
        echo "== 附：nm 符号表里的 vector<int>::push_back(const int&) 实例 =="
        nm build/cpp_symbols | grep "push_backERKi" | awk '{print $3}'
        nm build/cpp_symbols | grep "push_backERKi" | awk '{print $3}' | c++filt
    } > "$LOGS/demangle.txt"
    echo "$mangled" | c++filt | sed 's/^/  │ /'
    echo "  │ gdb info symbol: $info_line"
    echo "$info_line" | grep -qF "$translated" \
        || die "c++filt 与 gdb demangle 不一致：$translated vs $info_line"
    ok "一致性断言通过：c++filt 与 gdb 的 demangler 对同一符号给出相同签名"
    grep -qF "std::vector<int, std::allocator<int> >::push_back(int const&)" "$LOGS/demangle.txt" \
        || die "nm 附证没拿到 vector<int>::push_back 的可读名"
    ok "附证落盘：nm 符号表 → c++filt（logs/demangle.txt 四段并列）"

    step "pretty" "姿势二：pretty-printer on/off 对照（组名 libstdc++-v6）"
    gdb -q -batch \
        -ex 'frame 0' \
        -ex 'info pretty-printer' \
        -ex 'print snapshot' \
        -ex 'frame 2' \
        -ex 'print words' \
        -ex 'disable pretty-printer .*libstdc' \
        -ex 'frame 0' \
        -ex 'print snapshot' \
        -ex 'frame 2' \
        -ex 'print words' \
        build/cpp_symbols cores/audit/core 2>&1 | tee "$LOGS/pretty.txt" >/dev/null
    grep -q "libstdc++-v6" "$LOGS/pretty.txt" || die "info pretty-printer 没看到 libstdc++-v6 组"
    grep -qF "std::vector of length 3, capacity 4 = {100, 200, 300}" "$LOGS/pretty.txt" \
        || die "pretty 版 snapshot 输出不符合实测形态"
    grep -qF 'std::vector of length 3, capacity 4 = {"alpha", "beta", "gamma"}' "$LOGS/pretty.txt" \
        || die "pretty 版 words 输出不符合实测形态"
    grep -q "1 of 2 printers enabled" "$LOGS/pretty.txt" \
        || die "disable 没生效——libstdc++ 的 pretty-printer 还挂着"
    grep -q "_M_impl" "$LOGS/pretty.txt" \
        || die "裸输出里没有 _M_impl 内部结构"
    ok "pretty 版：std::vector of length 3, capacity 4 = {100, 200, 300}"
    ok "裸版：_Vector_base/_M_impl/_M_start/_M_finish/_M_end_of_storage 全部现形"
    note "disable 的 locator 是纯正则：.*libstdc 匹配 objfile 路径——组名里的 ++ 是元字符，别直接拿组名当正则"

    step "internals" "姿势三：关掉 pretty 后按内部字段取证（与 pretty 输出对账）"
    gdb -q -batch \
        -ex 'frame 0' \
        -ex 'disable pretty-printer .*libstdc' \
        -ex 'print snapshot._M_impl._M_start' \
        -ex 'print snapshot._M_impl._M_finish - snapshot._M_impl._M_start' \
        -ex 'print snapshot._M_impl._M_end_of_storage - snapshot._M_impl._M_start' \
        -ex 'print snapshot._M_impl._M_start[0]' \
        -ex 'print snapshot._M_impl._M_start[2]' \
        build/cpp_symbols cores/audit/core 2>&1 | tee "$LOGS/internals.txt" >/dev/null
    grep -qE "::pointer\) 0x[0-9a-f]+" "$LOGS/internals.txt" || die "_M_start 不是合法地址"
    grep -qE '\$[0-9]+ = 3$' "$LOGS/internals.txt" || die "size(_M_finish - _M_start) ≠ 3"
    grep -qE '\$[0-9]+ = 4$' "$LOGS/internals.txt" || die "capacity(_M_end_of_storage - _M_start) ≠ 4"
    grep -qE '\$[0-9]+ = 100$' "$LOGS/internals.txt" || die "首元素 _M_start[0] ≠ 100"
    grep -qE '\$[0-9]+ = 300$' "$LOGS/internals.txt" || die "末元素 _M_start[2] ≠ 300"
    {
        echo "== 与 pretty 输出对账（logs/pretty.txt） =="
        echo "pretty: length 3          <-> 裸内部: _M_finish - _M_start = 3"
        echo "pretty: capacity 4        <-> 裸内部: _M_end_of_storage - _M_start = 4"
        echo "pretty: {100, 200, 300}   <-> 裸内部: _M_start[0] = 100, _M_start[2] = 300"
        echo "pretty 隐藏的: 堆指针 _M_start 本身、三指针布局、capacity 与 length 的差值来自 push_back 倍增"
    } >> "$LOGS/internals.txt"
    sed -n '/== 与 pretty/,$p' "$LOGS/internals.txt" | sed 's/^/  │ /'
    ok "对账成立：length 3 / capacity 4 / {100,200,300} 与姿势二的 pretty 输出一一对应"

    step "verdict" "四姿势结论与项目 26 的衔接"
    {
        echo "姿势一 demangle：mangled 名（_Z 开头）经 c++filt 翻译，与 gdb info symbol 逐字一致"
        echo "姿势二 pretty on/off：std::vector of length 3, capacity 4 = {…} vs _M_impl 裸结构"
        echo "姿势三 裸内部：_M_finish - _M_start = 3、_M_start[0] = 100——证据直接来自三指针布局"
        echo "姿势四 bt 对照：#0/#1 帧 mangled vs demangled——同一现场两种可读性，切换命令一行"
        echo "衔接项目 26：动态库导出的帧名（libc/libstdc++ 非模板函数）来自 .dynsym，strip 后仍在；"
        echo "模板实例是用户二进制的弱符号，strip 后成 ?? ()——但 mangled 名经 c++filt 仍是可读线索"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    grep -q "项目 26" "$LOGS/verdict.txt" || die "verdict 缺项目 26 衔接说明"
    ok "结论落盘 logs/verdict.txt"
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
