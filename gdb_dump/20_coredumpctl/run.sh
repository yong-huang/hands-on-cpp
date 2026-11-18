#!/usr/bin/env bash
# =============================================================================
# 20 · systemd-coredump 与 coredumpctl —— 生产服务器的 core 管家（Lima VM）
# 用法: ./run.sh [crash|analyze|clean|all]   (默认 all)
# 依赖: Lima VM（cka-vm，Ubuntu 24.04，已装 systemd-coredump + gdb + gcc）
#       宿主机需 limactl（本机已有 cka-vm）
# 说明: 崩溃发生在 Lima VM 内（真实生产路径）：systemd-coredump 接管转储
#       → journald 收编 → coredumpctl list/info/dump/gdb 四连
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"

step() { echo; echo "=====> [$1] $2"; }
ok()   { echo "  ✅ $*"; }
note() { echo "  ⚠️  $*"; }
die()  { echo "  ❌ $*" >&2; exit 1; }

VM="cka-vm"
LOGS=logs

vm() { limactl shell "$VM" -- bash -c "$1"; }

# ---- 环境哨兵：没有 limactl 就无法进行（容器内也可用 limactl？不能，必须宿主机）----
if ! command -v limactl >/dev/null 2>&1; then
    die "需要 limactl（Lima VM 管理工具，本仓库用 Lima 跑生产路径实验）"
fi
limactl list 2>/dev/null | grep -q "^$VM .* Running" || {
    step "boot" "启动 Lima VM $VM"
    limactl start "$VM" --tty=false >/dev/null 2>&1
    ok "VM 已就绪"
}

# VM 内工具自检（gdb/gcc/systemd-coredump 缺就装）
vm 'command -v gdb >/dev/null && command -v gcc >/dev/null' || {
    step "provision" "VM 内缺工具 —— apt 安装 gdb/gcc"
    vm 'sudo apt-get update -qq >/dev/null 2>&1; sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq gdb gcc >/dev/null 2>&1'
    ok "工具安装完成"
}
vm 'dpkg -s systemd-coredump >/dev/null 2>&1' || {
    step "provision" "VM 内缺 systemd-coredump —— 安装（core_pattern 自动切为管道模式）"
    vm 'sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq systemd-coredump >/dev/null 2>&1'
    ok "systemd-coredump 安装完成"
}

do_crash() {
    step "crash" "VM 内编译并崩溃：systemd-coredump 接管转储"
    vm 'mkdir -p ~/work && cat > ~/work/crashme.c <<'"'"'CEOF'"'"'
#include <stdio.h>
#include <unistd.h>
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("crashme: pid=%d 即将崩出\n", getpid());
    sleep(1);
    char *p = NULL;
    *p = 1;
    printf("永远不会执行\n");
    return 0;
}
CEOF
gcc -g -O0 -o ~/work/crashme ~/work/crashme.c'
    ok "编译完成（VM 内 ~/work/crashme）"
    echo "  ---- core_pattern（VM 内） ----"
    vm 'cat /proc/sys/kernel/core_pattern' | sed 's/^/  │ /'
    vm '~/work/crashme >/dev/null 2>&1 || true'
    sleep 2
    vm 'sudo coredumpctl list 2>&1 | tail -2' | sed 's/^/  │ /'
    ok "coredumpctl list 可见本次崩溃（journald 收编，不再有裸 core 文件）"
}

do_analyze() {
    step "info" "coredumpctl info：崩溃元数据（信号/PID/时间/栈摘要）"
    mkdir -p "$LOGS"
    vm 'sudo coredumpctl info crashme 2>&1 | head -20' | tee "$LOGS/info.txt" | sed 's/^/  │ /'
    grep -q "Signal" "$LOGS/info.txt" || die "info 里没有 Signal 字段"

    step "dump" "coredumpctl dump：把 journald 里的 core 导出为普通文件"
    vm 'sudo coredumpctl dump crashme -o /tmp/exported.core 2>&1 | tail -1'
    vm 'ls -la /tmp/exported.core' | sed 's/^/  │ /'
    ok "导出成功 —— 项目 1-19 的所有 gdb 手法都能直接用于这个导出的 core"

    step "gdb" "coredumpctl gdb：一键进入带符号的调试会话"
    vm 'printf "bt 4\nquit\n" | sudo coredumpctl gdb crashme 2>&1 | grep -E "#0|#1|Program terminated" | head -5' \
        | tee "$LOGS/gdb.txt" | sed 's/^/  │ /'
    vm 'printf "bt 4\nquit\n" | sudo coredumpctl gdb crashme 2>&1 | grep -c "crashme.c"' > "$LOGS/gdbcheck.txt" || true
    grep -q "[1-9]" "$LOGS/gdbcheck.txt" || die "coredumpctl gdb 没有定位到 crashme.c"
    ok "coredumpctl gdb：一键进入调试会话，bt 直达 crashme.c"

    step "verdict" "裸 core_pattern 与 systemd-coredump 的对照"
    {
        echo "裸模式（项目 1-19）：core_pattern=core → core 文件落 cwd，gdb 手动对文件"
        echo "systemd-coredump：管道模式 → journald 收编 → coredumpctl 统一管理"
        echo "  list：崩溃登记表（时间/PID/信号）"
        echo "  info：单次崩溃的完整元数据"
        echo "  dump：导出为普通 core 文件（老手法全能用）"
        echo "  gdb：一键带符号调试会话（自动找二进制与 core）"
        echo "生产取舍：裸模式适合容器内自控；systemd-coredump 适合有 systemd 的宿主机/VM"
    } | tee "$LOGS/verdict.txt" | sed 's/^/  │ /'
    ok "对照结论落盘 logs/verdict.txt"
}

do_clean() {
    step "clean" "清理 VM 内的崩溃记录与工作文件"
    vm 'sudo coredumpctl remove 2>/dev/null; rm -rf ~/work'
    rm -rf "$LOGS"
    ok "已清理"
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
