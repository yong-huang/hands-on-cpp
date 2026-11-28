# =============================================================================
# 案 03 · 日志轮转（log_rotate）期望值 —— run.sh 将 source 本文件
# 现象：拼接段路径越过缓冲容量，写坏相邻（堆顶）chunk 的 size 记账字段；
#       崩溃不在写点，而在之后另一函数的 malloc —— glibc 检测到
#       "malloc(): corrupted top size" abort（exit 134）。案发函数仍在栈上，
#       bt 里可同时看到崩溃帧与案发帧。
# =============================================================================
EXPECT_EXIT=134            # SIGABRT
STRIPPED=no
BT_GREP=(                  # 对 `gdb -batch -ex 'bt 30' -ex 'thread apply all bt 8' <bin> <core>` 输出的 egrep 断言
  'log_rotate\.c:[0-9]+'      # bt 崩溃帧落到业务源码行
  'report_manifest'           # 业务函数（崩溃点所在帧：清单缓冲 malloc 引爆）
  'corrupted'                 # glibc 检测消息（malloc_printerr 帧参数原文 "malloc(): corrupted top size"）
  'rotate_stage'              # 案发函数（真凶写点所在帧，仍在栈上 —— 两层结论同框）
)
STDERR_GREP=(
  'corrupted'                 # 程序 stderr 的 glibc 横幅
)
