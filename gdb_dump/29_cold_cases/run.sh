#!/usr/bin/env bash
# =============================================================================
# 29 · 终极悬案卷 —— 12 案限时断案：一条命令生成全部事故现场并自检
# 用法: ./run.sh [generate|check|clean|all]   (默认 all = generate)
#   generate  编译 12 案源码 → 真实崩溃收核 → 无符号案分离/剥离符号 → gdb 自检
#   check     不重新崩溃，只对现有 core 重跑断言（复核用）
#   clean     清空 cases/ 现场（answers/ 源码与答案卷保留，可重新 generate）
# 依赖: docker + gdb-lab:ubuntu24 镜像（gcc/g++ 13.3, gdb 15.1）
# 说明: 断案期间请只看 cases/ 与 reports/——answers/ 是答案卷与遮蔽源码
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

IMAGE="gdb-lab:ubuntu24"
# 可用 GDB_CASES="01 06" 只生成子集（默认全卷 12 案）
CASES="${GDB_CASES:-01 02 03 04 05 06 07 08 09 10 11 12}"

if ! command -v gdb >/dev/null 2>&1; then
    command -v docker >/dev/null 2>&1 || die "需要 docker（本仓库用 OrbStack）"
    docker image inspect "$IMAGE" >/dev/null 2>&1 \
        || die "缺镜像 $IMAGE —— 构建步骤见 docs/gdb-core-dump.md 的「环境配置」"
    step "enter-container" "宿主机没有 gdb —— 送进 $IMAGE 执行"
    docker_env=()
    [ -n "${GDB_CASES:-}" ] && docker_env=(-e GDB_CASES="$GDB_CASES")
    exec docker run --rm ${docker_env[@]+"${docker_env[@]}"} -v "$PWD":/work -w /work --ulimit core=-1 "$IMAGE" \
        bash ./run.sh "$@"
fi

# 案号 → 两位目录名
case_dir() { printf "cases/case_%s" "$1"; }

# 载入一案的期望值（expected.sh 契约见 answers/sources/case_NN/ 内文件头注释）
load_expect() {
    local src="answers/sources/case_$1"
    [ -f "$src/expected.sh" ] || die "case_$1 缺 expected.sh"
    # shellcheck disable=SC1090
    source "$src/expected.sh"
    EXPECT_EXIT="${EXPECT_EXIT:?case_$1 expected.sh 缺 EXPECT_EXIT}"
    STRIPPED="${STRIPPED:-no}"
    declare -p BT_GREP    >/dev/null 2>&1 || BT_GREP=()
    declare -p STDERR_GREP >/dev/null 2>&1 || STDERR_GREP=()
    STRIPPED_EXPECT="${STRIPPED_EXPECT:-}"
}

# 编译一案：单源文件 → cases/case_NN/<二进制>；含线程 API 则自动加 -pthread
build_one() {
    local n="$1" cdir; cdir="$(case_dir "$n")"
    local srcfile; srcfile=$(ls answers/sources/case_$n/*.c answers/sources/case_$n/*.cpp 2>/dev/null | head -1)
    [ -n "$srcfile" ] || die "case_$n 找不到源文件"
    local bin; bin=$(basename "$srcfile"); bin="${bin%.*}"
    mkdir -p "$cdir"
    local cc="gcc"; [[ "$srcfile" == *.cpp ]] && cc="g++"
    local flags="-g -O0 -Wall -Wextra"
    grep -qE "pthread_create|std::thread|std::mutex" "$srcfile" && flags="$flags -pthread"
    $cc $flags -o "$cdir/$bin" "$srcfile"
    printf "%s" "$bin"
}

# 无符号案：分离符号（保留 build-id）→ strip 现场二进制
strip_one() {
    local cdir="$1" bin="$2"
    objcopy --only-keep-debug "$cdir/$bin" "$cdir/$bin.debug"
    strip "$cdir/$bin"
}

# 提取 PIE 加载基址（core 里二进制首个映射区起点；映射表 objfile 列是绝对路径，按后缀匹配）
load_base() {
    local cdir="$1" bin="$2"
    gdb -q -batch -ex 'info proc mappings' "$cdir/$bin" "$cdir/core" \
        | awk -v b="$bin" '$NF ~ ("/" b "$") { print $1; exit }'
}

# gdb 断言：bt 全景逐条 egrep；证据存 answers/evidence/（核分阶段才看，断案期间属于 sealed 区）
check_bt() {
    local n="$1" cdir="$2" bin="$3"; shift 3
    local out="answers/evidence/case_${n}_bt.txt"
    mkdir -p answers/evidence
    gdb -q -batch -ex 'bt 30' -ex 'thread apply all bt 8' \
        "$cdir/$bin" "$cdir/core" >"$out" 2>&1 || true
    local p
    for p in "${BT_GREP[@]}"; do
        grep -Eq "$p" "$out" || die "case_$n bt 断言未命中：$p（证据 $out）"
    done
}

# 无符号案破译断言：addr2line 直译 PC（基址换算）+ add-symbol-file 恢复符号
check_stripped() {
    local n="$1" cdir="$2" bin="$3"
    [ -f "$cdir/$bin.debug" ] || die "case_$n 缺分离符号文件 $bin.debug"
    # ① 现场无符号：bt 里不得出现业务源文件名
    if grep -q "$bin\.\(c\|cpp\):" "answers/evidence/case_${n}_bt.txt"; then
        die "case_$n 应为无符号现场，bt 却出现了源码行（strip 失效？）"
    fi
    # ② addr2line 直译：把 bt 各帧地址逐个换算（PC - 基址 → 链接期 vaddr）
    local base; base=$(load_base "$cdir" "$bin")
    [ -n "$base" ] || die "case_$n 没提取到加载基址"
    # 期望串归一化：函数名可能带模板/(anonymous namespace) 修饰、路径前缀随挂载而变，
    # 只锚定最后一个 token 里的"源文件:行号"
    local expect_line="${STRIPPED_EXPECT##* }"
    expect_line="${expect_line##*/}"
    [ -n "$expect_line" ] || die "case_$n 的 STRIPPED_EXPECT 为空"
    mkdir -p answers/evidence
    : >"answers/evidence/case_${n}_addr2line.txt"
    local addr pc vaddr hit=""
    while read -r addr; do
        pc=$(( 16#${addr#0x} )); vaddr=$(( pc - 16#${base#0x} ))
        addr2line -e "$cdir/$bin.debug" -f -C 0x"$(printf %x "$vaddr")" \
            | tr '\n' ' ' >>"answers/evidence/case_${n}_addr2line.txt"
        echo >>"answers/evidence/case_${n}_addr2line.txt"
        if grep -qF "$expect_line" "answers/evidence/case_${n}_addr2line.txt"; then hit=1; fi
    done < <(gdb -q -batch -ex 'bt 30' "$cdir/$bin" "$cdir/core" 2>/dev/null \
        | grep -oE '#[0-9]+ +0x[0-9a-f]+' | awk '{print $2}' | sort -u)
    [ -n "$hit" ] || die "case_$n addr2line 未译出期望：$expect_line（证据 answers/evidence/case_${n}_addr2line.txt）"
    # ③ add-symbol-file 恢复符号：-o 基址（gdb 15 的 PIE 正确形式），业务源码行重新出现在 bt
    gdb -q -batch -ex "add-symbol-file -o $base $cdir/$bin.debug" \
        -ex 'bt 30' "$cdir/$bin" "$cdir/core" >"answers/evidence/case_${n}_restored.txt" 2>&1 || true
    grep -Eq "$bin\.(c|cpp):[0-9]+" "answers/evidence/case_${n}_restored.txt" \
        || die "case_$n add-symbol-file 后 bt 仍无源码行（基址/命令不对）"
}

do_generate() {
    step "generate" "12 案事故现场：编译 → 真实崩溃 → 收核 → 自检（core 能否唯一指认根因）"
    rm -rf cases answers/evidence && mkdir -p cases
    local n bin cdir rc summary=""
    for n in $CASES; do
        cdir="$(case_dir "$n")"
        load_expect "$n"
        bin=$(build_one "$n")
        [ "$STRIPPED" = yes ] && strip_one "$cdir" "$bin"
        ( cd "$cdir" && ulimit -c unlimited && ./"$bin" >stderr.log 2>&1 ) && rc=0 || rc=$?
        [ "$rc" -eq "$EXPECT_EXIT" ] || die "case_$n 期望 exit $EXPECT_EXIT，实际 $rc"
        [ -s "$cdir/core" ] || die "case_$n 的 core 没落盘"
        local sp=""
        [ "$STRIPPED" = yes ] && sp=" · 无符号案"
        ok "case_$n：exit $EXPECT_EXIT，core 落盘（$bin）$sp"
        for p in "${STDERR_GREP[@]}"; do
            grep -Eq "$p" "$cdir/stderr.log" || die "case_$n stderr 断言未命中：$p"
        done
        check_bt "$n" "$cdir" "$bin"
        [ "$STRIPPED" = yes ] && check_stripped "$n" "$cdir" "$bin"
        summary+=$(printf "| %s | %s | %s | %s |\n" "$n" "$bin" "$EXPECT_EXIT" \
            "$([ "$STRIPPED" = yes ] && echo "🔒 无符号" || echo "带符号")")
    done
    step "summary" "12 案就绪一览（现场在 cases/case_NN/，断案期间答案卷别开）"
    echo "| 案 | 二进制 | exit | 形态 |"
    echo "|:--:|:---|:--:|:---|"
    echo "$summary"
    ok "全部自检通过 —— 每份 core 都能唯一指认根因（断言证据在 answers/evidence/，核分阶段才看）"
}

do_check() {
    step "check" "对现有 core 重跑断言（不重新崩溃）"
    local n bin cdir
    for n in $CASES; do
        cdir="$(case_dir "$n")"
        [ -s "$cdir/core" ] || die "case_$n 没有 core，先 ./run.sh generate"
        load_expect "$n"
        bin=$(ls "$cdir" | grep -Ev 'core|debug|stderr' | head -1)
        check_bt "$n" "$cdir" "$bin"
        [ "$STRIPPED" = yes ] && check_stripped "$n" "$cdir" "$bin"
        ok "case_$n 断言全过"
    done
    ok "12 案复核完毕，现场未动"
}

do_clean() {
    step "clean" "清空断案现场（answers/ 与 reports/ 保留）"
    rm -rf cases answers/evidence
    ok "已清理 —— 重新断案 ./run.sh generate 即可（地址随 ASLR 每次不同）"
}

main() {
    local target="${1:-all}"
    case "$target" in
        generate) do_generate ;;
        check)    do_check ;;
        clean)    do_clean ;;
        all)      do_generate ;;
        *) echo "可用: generate | check | clean | all" >&2; exit 1 ;;
    esac
}
main "$@"
