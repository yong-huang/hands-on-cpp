#!/usr/bin/env bash
# =============================================================================
# 01 · 编译链接全流程 —— 四阶段拆解 / 两类链接错误 / 符号表解剖
# 用法: ./compile_link.sh [stages|errors|symbols|clean|all]   (默认 all)
# 依赖: clang++（Apple clang，macOS 自带）、nm（binutils 同名工具）
# 说明: all 不自动 clean —— build/ 与 logs/ 里的中间产物就是本实验的教材，
#       解剖完再手动执行 ./compile_link.sh clean
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

CXX="clang++"
CXXFLAGS="-std=c++20 -Wall -Wextra"
BUILD=build
LOGS=logs

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
note() { echo "  ⚠️  $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

prepare() {
    mkdir -p "$BUILD" "$LOGS"
}

compile_main_pair() {
    # 把两份正常源文件推进到 .o —— .o 是编译器交出的半成品，链接器是它唯一的买家
    $CXX $CXXFLAGS -c main.cpp       -o "$BUILD/main.o"
    $CXX $CXXFLAGS -c math_utils.cpp -o "$BUILD/math_utils.o"
}

do_stages() {
    step "stages" "四阶段拆解：同一程序从 .cpp 到可执行文件"
    prepare
    local t="$BUILD/twice"

    step "stage-1" "预处理 (-E)：展开 #include 与 #pragma once，得到纯 C++ 文本 .i"
    $CXX $CXXFLAGS -E main.cpp -o "$t.i"
    ok "$(wc -l < main.cpp | tr -d ' ') 行源码 → $(wc -l < "$t.i") 行 .i（膨胀全部来自头文件展开）"
    note "grep -n 'int add' $t.i 能看到 math_utils.h 的声明被搬了进来；条件编译只剩活代码"

    step "stage-2" "编译 (-S)：.i → 汇编 .s（人类可读的机器指令文本）"
    $CXX $CXXFLAGS -S main.cpp -o "$t.s"
    ok "生成 $t.s；add 在汇编里以修饰名 __Z3addii 出现（C++ 名字修饰，允许重载共存）"

    step "stage-3" "汇编 (-c)：.s → 目标文件 .o（本机 Mach-O 二进制半成品）"
    compile_main_pair   # 每个 .cpp 是独立编译单元，各自产出 .o；链接器稍后统一对接
    $CXX $CXXFLAGS -c main.cpp -o "$t.o"
    ok "生成 $BUILD/main.o、$BUILD/math_utils.o；此时 add/g_calls 只有引用登记（欠条），没有实现体"

    step "stage-4" "链接：main.o + math_utils.o → 可执行文件（补齐全部欠条）"
    $CXX $CXXFLAGS -o "$BUILD/demo" "$BUILD/main.o" "$BUILD/math_utils.o"
    ok "生成 $BUILD/demo"

    step "run" "运行成品：链接器已把调用与实现接上"
    "$BUILD/demo"
    ok "输出与源码逻辑一致 —— 跨文件符号解析成功"
}

do_errors() {
    step "errors" "亲手制造两类链接错误，报错原文落盘 logs/"
    prepare
    compile_main_pair

    step "error-1" "undefined symbol：有声明、无定义"
    $CXX $CXXFLAGS -c broken_ref.cpp -o "$BUILD/broken_ref.o"
    ok "broken_ref.o 编译通过 —— 编译器只认声明，不看定义是否存在"
    # 预期失败：链接必挂，|| true 让脚本继续，报错原文即教材
    $CXX $CXXFLAGS -o "$BUILD/broken_ref_demo" "$BUILD/broken_ref.o" \
        >"$LOGS/undefined_symbol.txt" 2>&1 || true
    grep -qi "undefined" "$LOGS/undefined_symbol.txt" \
        || die "undefined_symbol.txt 里没有预期关键词，人工检查"
    ok "报错原文已存 $LOGS/undefined_symbol.txt"
    echo "  ---- 报错原文 ----"
    sed 's/^/  │ /' "$LOGS/undefined_symbol.txt"

    step "error-2" "duplicate symbol：同一符号两处定义（ODR 违例）"
    $CXX $CXXFLAGS -c broken_dup.cpp -o "$BUILD/broken_dup.o"
    $CXX $CXXFLAGS -o "$BUILD/broken_dup_demo" "$BUILD/main.o" "$BUILD/math_utils.o" "$BUILD/broken_dup.o" \
        >"$LOGS/duplicate_symbol.txt" 2>&1 || true
    grep -qi "duplicate" "$LOGS/duplicate_symbol.txt" \
        || die "duplicate_symbol.txt 里没有预期关键词，人工检查"
    ok "报错原文已存 $LOGS/duplicate_symbol.txt"
    echo "  ---- 报错原文 ----"
    sed 's/^/  │ /' "$LOGS/duplicate_symbol.txt"
}

do_symbols() {
    step "symbols" "nm 解剖符号表：static 藏得住，extern 与 inline 藏不住"
    prepare
    compile_main_pair

    step "nm-1" "math_utils.o 对外符号（管道接 c++filt 把修饰名还原成 C++ 原名；BSD nm 无 -C）"
    echo "  ---- nm -g $BUILD/math_utils.o | c++filt ----"
    nm -g "$BUILD/math_utils.o" | c++filt | sed 's/^/  │ /'
    note "add(int, int) 与 _g_calls 在列 —— 它们对外营业（external linkage）"

    step "nm-2" "static 函数的符号长什么样：local（小写标记），链接器不拿它对外解析"
    local sym_line
    sym_line="$(nm "$BUILD/math_utils.o" | c++filt | grep "secret_offset" || true)"
    [ -n "$sym_line" ] || die "nm 输出中未找到 secret_offset，人工检查"
    echo "  │ $sym_line"
    if echo "$sym_line" | grep -qE " [a-z] "; then
        ok "类型列为小写 t —— local 符号：链接期不可对外解析，别的 .cpp 永远用不到它"
    else
        note "类型列非小写，与教学预期不符，人工检查"
    fi
    note "BSD nm 与 GNU nm 默认都列 local 符号（小写标记）；nm -g 在两个平台都只列对外符号"

    step "nm-3" "链接前的 main.o：add/g_calls 是 U（undefined，欠条）"
    echo "  ---- nm $BUILD/main.o | c++filt（节选）----"
    nm "$BUILD/main.o" | c++filt | grep -E "add|g_calls|twice" | sed 's/^/  │ /' || true

    step "nm-4" "链接后的可执行文件：欠条兑现成实现体"
    $CXX $CXXFLAGS -o "$BUILD/demo" "$BUILD/main.o" "$BUILD/math_utils.o"  # 子命令自包含
    echo "  ---- nm $BUILD/demo | c++filt（节选）----"
    nm "$BUILD/demo" | c++filt | grep -E "_main|add|g_calls|twice" | sed 's/^/  │ /' || true
    ok "对比 nm-3/nm-4：U 消失、实现体出现 —— 这就是链接器做的事"
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD" "$LOGS"
    ok "$BUILD/ 与 $LOGS/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        stages)  do_stages ;;
        errors)  do_errors ;;
        symbols) do_symbols ;;
        clean)   do_clean ;;
        all)     do_stages; do_errors; do_symbols ;;
        *) echo "可用: stages | errors | symbols | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
