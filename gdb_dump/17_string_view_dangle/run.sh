#!/usr/bin/env bash
# =============================================================================
# 17 · string_view 悬垂 —— 引用语义的视图，指向已释放的堆
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: docker + gdb-lab:ubuntu24 镜像（g++ 13.3 / gdb 15.1）
# 说明: string_view 只存 (ptr,len) 二元组、不持有内存；case A 临时绑定、case B 容器
#       元素析构 → ≥128KB 的大 string 走 mmap 分配，free 即 munmap → 使用视图必崩；
#       case C 对照：push_back 扩容搬移只浅拷贝 string 对象，堆缓冲不动 → 不悬垂不崩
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
    g++ -g -O0 -Wall -Wextra -o build/string_view_dangle string_view_dangle.cpp
}

# map_miss <hex指针> <mappings文件>：输出包含该指针的区间（空串=不在任何区间）
map_miss() {
    local pdec=$(( 16#${1#0x} )) hit="" s sd ed
    while read -r s e _; do
        case "$s" in 0x*) ;; *) continue ;; esac
        sd=$(( 16#${s#0x} )); ed=$(( 16#${e#0x} ))
        if [ "$pdec" -ge "$sd" ] && [ "$pdec" -lt "$ed" ]; then hit="$s-$e"; break; fi
    done < <(grep -E "^[[:space:]]*0x[0-9a-f]+" "$2")
    echo "$hit"
}

do_crash() {
    build_all
    step "crash" "string_view 悬垂：temp/elem 真实 SIGSEGV，grow 对照不崩"
    ulimit -c unlimited
    rm -rf cores/* && mkdir -p cores/temp cores/elem cores/grow

    local rc=0
    (cd cores/temp && ../../build/string_view_dangle temp >temp_run.log 2>&1) || rc=$?
    [ "$rc" -eq 139 ] || die "temp 期望 139（SIGSEGV），实际 $rc"
    [ -s cores/temp/core ] || die "temp 的 core 没落盘"
    ok "temp：exit 139，core 落盘"
    echo "  ---- 程序自述（stdout 原文，崩溃前已落袋） ----"
    sed 's/^/  │ /' cores/temp/temp_run.log

    rc=0
    (cd cores/elem && ../../build/string_view_dangle elem >elem_run.log 2>&1) || rc=$?
    [ "$rc" -eq 139 ] || die "elem 期望 139（SIGSEGV），实际 $rc"
    [ -s cores/elem/core ] || die "elem 的 core 没落盘"
    ok "elem：exit 139，core 落盘"
    echo "  ---- 程序自述（stdout 原文，崩溃前已落袋） ----"
    sed 's/^/  │ /' cores/elem/elem_run.log

    rc=0
    (cd cores/grow && ../../build/string_view_dangle grow >grow_run.log 2>&1) || rc=$?
    [ "$rc" -eq 0 ] || die "grow 对照组期望正常退出 0，实际 $rc"
    [ ! -e cores/grow/core ] || die "grow 对照组不该产 core"
    ok "grow：exit 0，扩容搬移后 sv 依然可读（对照实验不崩、不产 core）"
    sed 's/^/  │ /' cores/grow/grow_run.log
}

# analyze_case <case名> <case函数名> <标记子串>
analyze_case() {
    local case="$1" fn="$2" marker="$3"
    [ -s "cores/$case/core" ] || die "缺 cores/$case/core —— 先跑 ./run.sh crash"

    step "analyze-$case" "$case：bt 定位使用行 + 读出视图 (ptr,len) 二元组"
    gdb -q -batch -ex 'bt 6' build/string_view_dangle "cores/$case/core" \
        | tee "$LOGS/bt_$case.txt" \
        | grep -E "Program terminated|^#0 |^#1 |sv\[0\]" | head -5 | sed 's/^/  │ /'
    grep -qF "$fn" "$LOGS/bt_$case.txt" || die "$case 的 bt 里没有 $fn 帧"
    grep -qF "char c = sv[0]" "$LOGS/bt_$case.txt" || die "$case 的 bt 没定位到 sv[0] 使用行"
    local line
    line=$(grep -oE "string_view_dangle.cpp:[0-9]+" "$LOGS/bt_$case.txt" | head -1)
    ok "崩溃定位：$line —— 视图的使用行（operator[] 返回 const char&，解引用落在调用方，bt #0 即案发地）"

    gdb -q -batch -ex 'p/d sv._M_len' -ex 'p sv' -ex 'p/x (void*)sv._M_str' \
        build/string_view_dangle "cores/$case/core" \
        | tee "$LOGS/view_$case.txt" | grep -E '^\$' | sed 's/^/  │ /'
    local ptr len pptr
    len=$(grep -E '^\$' "$LOGS/view_$case.txt" | head -1 | awk '{print $NF}')
    ptr=$(grep -E '^\$' "$LOGS/view_$case.txt" | tail -1 | grep -oE "0x[0-9a-f]+" | head -1)
    [ -n "$ptr" ] || die "$case 没读出 sv._M_str"
    [ -n "$len" ] && [ "$len" -ge 131072 ] || die "$case 的 len=$len，不满足 ≥128KB mmap 阈值前提"
    if grep -qF "Cannot access memory" "$LOGS/view_$case.txt"; then
        ok "p sv 当场报 Cannot access memory —— 悬垂视图连 pretty-printer 都读不动"
    else
        note "本次环境 string_view 无 pretty-printer 报错（不影响 (ptr,len) 取证）"
    fi
    pptr=$(grep -oE "ptr=0x[0-9a-f]+" "cores/$case/${case}_run.log" | head -1 | cut -d= -f2)
    [ "$ptr" = "$pptr" ] || die "$case core 读出的 ptr($ptr) 与程序自述($pptr)不一致"
    ok "视图二元组 (ptr=$ptr, len=$len) —— 与程序自述一致；len ≥ 128KB → mmap 分配"

    step "reconcile-$case" "$case：info proc mappings 对账 —— ptr 不在任何映射区间"
    gdb -q -batch -ex 'info proc mappings' build/string_view_dangle "cores/$case/core" \
        | tee "$LOGS/mappings_$case.txt" >/dev/null
    local nmap hit literal
    nmap=$(grep -cE "^[[:space:]]*0x[0-9a-f]+" "$LOGS/mappings_$case.txt")
    hit=$(map_miss "$ptr" "$LOGS/mappings_$case.txt")
    literal=$(grep -E "^[[:space:]]*0x[0-9a-f]+" "$LOGS/mappings_$case.txt" | grep -F "$ptr" || true)
    [ -z "$hit" ] || die "$case 的 ptr 落在映射区间 $hit —— 不符合悬垂预期"
    [ -z "$literal" ] || die "$case 的 ptr 出现在映射表中 —— 不符合悬垂预期"
    {
        echo "== case $case：sv._M_str=$ptr（len=$len；程序自述 ptr=$pptr，同一运行一致） =="
        echo "mappings 共 $nmap 行区间；文本 grep \"$ptr\" 命中 0 行；区间包含判断：无命中"
        echo "结论：悬垂 ptr 不在任何映射区间 —— mmap 堆块 free 即 munmap 的地址空洞（对账手法同项目 5）"
    } | tee -a "$LOGS/dangling.txt" | sed 's/^/  │ /'
    ok "对账通过：$nmap 行区间无一包含 $ptr（证据落盘 logs/dangling.txt）"
}

do_analyze() {
    build_all
    mkdir -p "$LOGS"
    rm -f "$LOGS/dangling.txt"
    analyze_case temp CaseTempBind "SVWEEP-TEMP-7749"
    analyze_case elem CaseElemErase "SVWEEP-ELEM-3312"

    step "bequest" "strings 在 core 里找回运行期副本 —— 悬垂 ≠ 没指向过"
    local nt ne
    strings -t x cores/temp/core | grep -F "SVWEEP-TEMP-7749" > "$LOGS/bequest_temp.txt"
    strings -t x cores/elem/core | grep -F "SVWEEP-ELEM-3312" > "$LOGS/bequest_elem.txt"
    [ -s "$LOGS/bequest_temp.txt" ] || die "temp core 里没找到运行期标记副本"
    [ -s "$LOGS/bequest_elem.txt" ] || die "elem core 里没找到运行期标记副本"
    nt=$(wc -l < "$LOGS/bequest_temp.txt"); ne=$(wc -l < "$LOGS/bequest_elem.txt")
    {
        echo "== temp core：SVWEEP-TEMP-7749 的运行期堆副本（strings -t x，文件偏移） =="
        head -3 "$LOGS/bequest_temp.txt"
        echo "...共 $nt 处（完整清单见 logs/bequest_temp.txt）"
        echo "== elem core：SVWEEP-ELEM-3312 的运行期堆副本 =="
        head -3 "$LOGS/bequest_elem.txt"
        echo "...共 $ne 处（完整清单见 logs/bequest_elem.txt）"
        echo "== 这些副本是谁留下的？ =="
        echo "视图指向的 256KB mmap 缓冲已被 munmap（core 里没有它）；命中的是造串过程"
        echo "倍增扩容时留下的 <128KB 中间副本——free 不清零、主堆页仍映射、core 整页拓印（呼应项目 9）"
        echo "完整标记 SVWEEP-TEMP-7749 编译期不存在于二进制（.rodata 只有 %04d 格式）——运行期堆副本是唯一存在证明"
    } | tee "$LOGS/bequest.txt" | sed 's/^/  │ /'
    ok "两份 core 各找回 $nt/$ne 处运行期副本：数据真实存在过、随后被释放"

    step "verdict" "本案结论（与小 string UAF 的分界）"
    {
        echo "string_view 只存 (ptr,len) 二元组 —— 引用语义，不持有内存、不延长生命周期"
        echo "case A/B 的悬垂根源：临时 string 析构 / erase 析构元素 → ≥128KB 缓冲 free 即 munmap → 使用视图必 SIGSEGV"
        echo "case C 对照：push_back 扩容只浅拷贝 32B 的 string 对象（ptr+size+cap），堆缓冲不动 → 不悬垂"
        echo "取证链：bt 定位使用行 → p sv 读 (ptr,len) → info proc mappings 对账 → strings 找回运行期副本"
        echo "与小 string 的分界：小分配在主堆、free 后页还映射着，tcache 复用下 UAF 时崩时不崩（项目 9）；本案走 mmap，必崩"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "结论与对照落盘 logs/verdict.txt"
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
