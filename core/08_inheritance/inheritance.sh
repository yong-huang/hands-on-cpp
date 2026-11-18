#!/usr/bin/env bash
# =============================================================================
# 08 · 继承体系 —— this 偏移实测 / 菱形两版对比 / 空基类优化
# 用法: ./inheritance.sh [offset|diamond|ebo|clean|all]   (默认 all)
# 依赖: clang++（Apple clang，macOS 自带）
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

CXX="clang++"
CXXFLAGS="-std=c++20 -Wall -Wextra"
BUILD=build

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }

prepare() { mkdir -p "$BUILD"; }

do_offset() {
    step "offset" "多重继承指针调整：Derived* 转 Base2* 地址偏移实测"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/offset" offset.cpp
    "$BUILD/offset"
    ok "Base2 子对象偏移 = sizeof(Base1)，this 调整由编译器在转换处完成"
}

do_diamond() {
    step "diamond" "菱形继承：非虚版两份 A（二义性）vs 虚继承版一份共享"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/diamond" diamond.cpp
    "$BUILD/diamond"
    ok "非虚版 sizeof 记录两份独立 A；虚继承版一份共享、无二义"
}

do_ebo() {
    step "ebo" "空类 sizeof==1 与空基类优化：继承零开销，成员占字节"
    prepare
    $CXX $CXXFLAGS -o "$BUILD/ebo" ebo.cpp
    "$BUILD/ebo"
    ok "四条 static_assert + 运行期断言通过，EBO 与 [[no_unique_address]] 实证"
}

do_clean() {
    step "clean" "清理全部中间产物（回到实验前状态）"
    rm -rf "$BUILD"
    ok "$BUILD/ 已删除"
}

main() {
    local target="${1:-all}"
    case "${target}" in
        offset)  do_offset ;;
        diamond) do_diamond ;;
        ebo)     do_ebo ;;
        clean)   do_clean ;;
        all)     do_offset; do_diamond; do_ebo ;;
        *) echo "可用: offset | diamond | ebo | clean | all" >&2; exit 1 ;;
    esac
}

main "$@"
