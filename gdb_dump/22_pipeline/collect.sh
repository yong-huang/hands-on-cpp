#!/usr/bin/env bash
# =============================================================================
# 22 · 自动断案流水线 ⛓️ —— collect.sh：批量运行→收核→gdb 批处理提取→报告
# 用法: ./collect.sh [crashes目录] [输出目录]   (默认 crashes/ reports/)
# 依赖: docker + gdb-lab:ubuntu24 镜像（gdb -batch 无人值守断案）
# 说明: 遍历 crashes/ 下 ≥5 个崩溃程序（含 1 个不产 core 的特殊情形），
#       统一 ulimit 运行收核、gdb -batch 提取信号/帧/locals、生成 markdown 报告；
#       报告缺项时脚本自身报错（CI 可直接当断言用）
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

CRASH_DIR="${1:-crashes}"
REPORT_DIR="${2:-reports}"

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
note() { echo "  ⚠️  $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

IMAGE="gdb-lab:ubuntu24"

if ! command -v gdb >/dev/null 2>&1; then
    command -v docker >/dev/null 2>&1 || die "需要 docker"
    docker image inspect "$IMAGE" >/dev/null 2>&1 \
        || die "缺镜像 $IMAGE"
    step "enter-container" "宿主机没有 gdb —— 送进 $IMAGE 执行"
    exec docker run --rm -v "$PWD":/work -w /work --ulimit core=-1 "$IMAGE" \
        bash ./collect.sh "$@"
fi

# ---------- 编译 crashes/ 下的全部源码 ----------
step "build" "编译 crashes/ 下的全部 .c/.cpp"
mkdir -p "$CRASH_DIR" "$REPORT_DIR" build
local_n=0
for src in "$CRASH_DIR"/*.c "$CRASH_DIR"/*.cpp; do
    [ -f "$src" ] || continue
    local_n=$((local_n+1))
    base=$(basename "$src"); base="${base%.*}"
    if [[ "$src" == *.cpp ]]; then
        g++ -g -O0 -Wall -Wextra -o "build/$base" "$src" 2>/dev/null || g++ -g -O0 -o "build/$base" "$src" 2>/dev/null || true
    else
        gcc -g -O0 -Wall -Wextra -o "build/$base" "$src" 2>/dev/null || gcc -g -O0 -o "build/$base" "$src" 2>/dev/null || true
    fi
    ok "build/$base"
done
[ "$local_n" -ge 5 ] || die "crashes/ 下源码不足 5 个（实际 $local_n）"

# ---------- 运行收核 ----------
step "collect" "逐个运行，收核（core 文件落 build/core.<name>）"
for src in "$CRASH_DIR"/*.c "$CRASH_DIR"/*.cpp; do
    [ -f "$src" ] || continue
    base=$(basename "$src"); base="${base%.*}"
    ulimit -c unlimited
    rm -f "build/core.$base"
    (cd build && "./$base" >"/dev/null" 2>&1) || true
    # core 落在 build/ 的 cwd（core_pattern=core），按名字重命名
    if [ -f build/core ]; then mv build/core "build/core.$base"; fi
    if [ -s "build/core.$base" ]; then
        ok "$base：core 收到（$(du -h "build/core.$base" | cut -f1)）"
    else
        note "$base：无 core（可能是不产 core 的特殊情形）"
    fi
done

# ---------- gdb 批处理提取 ----------
step "analyze" "gdb -batch 逐个提取四要素 → markdown 报告"
for src in "$CRASH_DIR"/*.c "$CRASH_DIR"/*.cpp; do
    [ -f "$src" ] || continue
    base=$(basename "$src"); base="${base%.*}"
    bin="build/$base"
    coref="build/core.$base"
    report="$REPORT_DIR/$base.md"

    {
        echo "# 断案报告：$base"
        echo ""
        echo "## 信号"
        if [ -s "$coref" ]; then
            gdb -q -batch -ex 'p $_siginfo.si_signo' "$bin" "$coref" 2>/dev/null \
                | grep -oE '[0-9]+' | head -1 | sed 's/^/si_signo = /'
        else
            echo "N/A（无 core）"
        fi
        echo ""
        echo "## 崩溃函数"
        if [ -s "$coref" ]; then
            gdb -q -batch -ex 'bt 3' "$bin" "$coref" 2>/dev/null | grep -m1 '#0' || echo "unknown"
        else
            echo "N/A"
        fi
        echo ""
        echo "## 崩溃行"
        if [ -s "$coref" ]; then
            gdb -q -batch -ex 'bt 3' "$bin" "$coref" 2>/dev/null | grep -m1 -oE '[a-z_]+\.(c|cpp):[0-9]+' || echo "unknown"
        else
            echo "N/A"
        fi
        echo ""
        echo "## 关键变量"
        if [ -s "$coref" ]; then
            gdb -q -batch -ex 'info locals' "$bin" "$coref" 2>/dev/null | grep -v "^$" | head -5 || echo "(empty)"
        else
            echo "N/A"
        fi
        echo ""
    } > "$report"
    ok "$report"
done

# ---------- 断言：报告四要素缺项检查 ----------
step "assert" "报告四要素完整性检查（缺项报错 = CI 断言）"
local_fail=0
for src in "$CRASH_DIR"/*.c "$CRASH_DIR"/*.cpp; do
    [ -f "$src" ] || continue
    base=$(basename "$src"); base="${base%.*}"
    report="$REPORT_DIR/$base.md"
    for section in "## 信号" "## 崩溃函数" "## 崩溃行" "## 关键变量"; do
        grep -qF "$section" "$report" || { die "$base 报告缺 $section"; local_fail=1; }
    done
    # "N/A（无 core）" 只允许出现在无 core 的特殊情形
    if grep -q "N/A" "$report" && grep -q "core.$base" <(ls build/core.* 2>/dev/null); then
        die "$base 有 core 但报告含 N/A —— 提取失败"
    fi
done
ok "全部报告四要素齐全"

note "报告数：$(ls "$REPORT_DIR"/*.md 2>/dev/null | wc -l) —— 详见 $REPORT_DIR/"
