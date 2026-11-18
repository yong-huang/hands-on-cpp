#!/bin/sh
# =============================================================================
# 管道模式 core handler：内核把 core 文件的字节流从 stdin 喂进来
# argv 来自 core_pattern 的占位符展开（内核经 /bin/sh -c 启动本脚本）：
#   $1=%e 程序名   $2=%p 进程号   $3=%s 杀死进程的信号编号   $4=%t 时间戳
# 这就是 systemd-coredump / apport 的同款接入机制（工业版会在这里做压缩与归档）
# =============================================================================
DST="/work/cores_dump/$1.pid$2.sig$3.$4.core"

cat > "$DST" || exit 1                          # stdin 读到 EOF 即完整 core
chmod 600 "$DST" 2>/dev/null || true

# handler 的 stdout/stderr 会被内核丢弃 —— 想留下痕迹只能自己写文件
echo "$(date '+%F %T') handler: 收到 $1 的 core (pid=$2 sig=$3 ts=$4) -> $(basename "$DST")" \
    >> /work/cores_dump/handler.log
