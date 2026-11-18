#!/usr/bin/env bash
# =============================================================================
# 03 · 内存分区与动态内存 —— 五区实测 / new vs malloc / ASan 抓泄漏 / placement new
# 用法: ./memory_zones.sh [zones|contract|leaks|placement|clean|all]   (默认 all)
# 依赖: clang++（Apple clang，macOS 自带）；泄漏检测走 ASan（macOS 无 valgrind）
# 说明: all 不自动 clean —— logs/ 里的两份 ASan 报告就是本实验的教材，
#       解剖完再手动执行 ./memory_zones.sh clean
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

CXX="clang++"
CXXFLAGS="-std=c++20 -Wall -Wextra"
ASANFLAGS="-fsanitize=address"
# macOS 的 Apple ASan 不支持 LeakSanitizer：显式 detect_leaks=1 会让 ASan 初始化直接
# 失效（实测），因此只开分配配对检查；泄漏检测用构造/析构计数断言（见 do_leaks）
ASAN_OPTIONS="alloc_dealloc_mismatch=1"
export ASAN_OPTIONS
BUILD=build
LOGS=logs

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
note() { echo "  ⚠️  $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

prepare() { mkdir -p "$BUILD" "$LOGS"; }

do_zones() {
    step "zones" "五区实测：一条程序打印栈/堆/全局/常量/代码的地址（无 ASan，看真实布局）"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/zones" zones.cpp
    "$BUILD/zones"
    ok "五区地址已打印；对照 README 分区表逐行归区"
}

do_contract() {
    step "contract" "new vs malloc 三大区别现场：类型安全 / 构造析构 / 失败行为"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/new_vs_malloc" new_vs_malloc.cpp
    "$BUILD/new_vs_malloc"
    ok "malloc 的裸内存是垃圾值、new 走了构造析构、失败行为两样"
}

do_leaks() {
    step "leaks" "泄漏与配对：泄漏用构造/析构计数断言（macOS 无 LSan），配对错误用 ASan 抓"
    prepare

    step "leak-1" "new 之后不 delete：程序不崩不报（泄漏是静默的），靠计数断言抓"
    $CXX $CXXFLAGS $ASANFLAGS -DLEAK_NEW -o "$BUILD/leak_new" leak_demo.cpp
    "$BUILD/leak_new" >"$LOGS/leak_new_behavior.txt" 2>&1
    local constructed destroyed
    constructed="$(grep -c "构造" "$LOGS/leak_new_behavior.txt" || true)"
    destroyed="$(grep -c "析构" "$LOGS/leak_new_behavior.txt" || true)"
    echo "  │ 构造 ${constructed} 次，析构 ${destroyed} 次"
    if [ "${constructed}" -le "${destroyed}" ]; then
        die "构造数 ≤ 析构数，泄漏未被计数捕获，人工检查"
    fi
    ok "构造 ${constructed} > 析构 ${destroyed} —— 有构造无析构就是泄漏的定义；报告存 logs/leak_new_behavior.txt"
    note "Linux 的 ASan 会用 LeakSanitizer 当场报此泄漏；macOS 无 LSan（实测），所以用计数断言"

    step "leak-2" "new[] 误写 delete → ASan 报 attempting free on address not malloc()-ed"
    $CXX $CXXFLAGS $ASANFLAGS -DLEAK_ARRAY -o "$BUILD/leak_array" leak_demo.cpp 2>"$LOGS/mismatch_warning.txt"
    if grep -q "mismatched-new-delete" "$LOGS/mismatch_warning.txt"; then
        note "编译器在编译期就已警告 -Wmismatched-new-delete（泄漏没有这种编译期警告）"
    fi
    # 预期失败：配对错误必须被 ASan 抓到
    if "$BUILD/leak_array" >"$LOGS/asan_mismatch.txt" 2>&1; then
        die "LEAK_ARRAY 版本竟以 0 退出，配对错误没被抓到，人工检查"
    fi
    grep -q "not malloc()-ed\|ERROR" "$LOGS/asan_mismatch.txt" \
        || die "asan_mismatch.txt 里没有 ASan 错误，人工检查"
    ok "配对错误被捕获，报告已存 logs/asan_mismatch.txt"
    grep -m1 "ERROR" "$LOGS/asan_mismatch.txt" | sed 's/^/  │ /' || true

    step "leak-3" "修复版（不带宏）：正确配对，ASan 零报告退出"
    $CXX $CXXFLAGS $ASANFLAGS -o "$BUILD/leak_fixed" leak_demo.cpp
    "$BUILD/leak_fixed" >"$LOGS/leak_fixed.txt" 2>&1
    constructed="$(grep -c "构造" "$LOGS/leak_fixed.txt" || true)"
    destroyed="$(grep -c "析构" "$LOGS/leak_fixed.txt" || true)"
    if grep -q "ERROR" "$LOGS/leak_fixed.txt" || [ "${constructed}" -ne "${destroyed}" ]; then
        die "修复版不应有 ASan 报告且构造/析构数应相等"
    fi
    ok "构造 ${constructed} = 析构 ${destroyed}，ASan 零报告退出"
}

do_asan() {
    step "asan" "ASan 在 macOS 上真正能抓的：堆越界写（红区被踩当场报）"
    prepare
    $CXX $CXXFLAGS $ASANFLAGS -o "$BUILD/overflow" overflow_demo.cpp
    # 预期失败：越界写必须被 ASan 抓到
    if "$BUILD/overflow" >"$LOGS/asan_overflow.txt" 2>&1; then
        die "越界写竟以 0 退出，ASan 未生效，人工检查"
    fi
    grep -q "heap-buffer-overflow" "$LOGS/asan_overflow.txt" \
        || die "asan_overflow.txt 里没有 heap-buffer-overflow，人工检查"
    ok "堆越界被捕获，报告已存 logs/asan_overflow.txt"
    grep -m2 "ERROR\|WRITE" "$LOGS/asan_overflow.txt" | sed 's/^/  │ /' || true
    note "无 ASan 的版本会静默破坏堆，崩在别处 —— 这就是『分配器损坏延迟爆炸』"
}

do_placement() {
    step "placement" "placement new：预分配 buffer 上构造，手动析构，内存复用"
    prepare
    $CXX $CXXFLAGS $ASANFLAGS -o "$BUILD/placement" placement.cpp
    "$BUILD/placement"
    ok "构造/手动析构/复用全链路正常（ASan 在场，越界会当场报）"
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD" "$LOGS"
    ok "$BUILD/ 与 $LOGS/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        zones)     do_zones ;;
        contract)  do_contract ;;
        leaks)     do_leaks ;;
        placement) do_placement ;;
        clean)     do_clean ;;
        all)       do_zones; do_contract; do_leaks; do_asan; do_placement ;;
        *) echo "可用: zones | contract | leaks | placement | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
