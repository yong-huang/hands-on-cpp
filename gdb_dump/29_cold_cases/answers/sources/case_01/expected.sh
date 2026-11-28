# =============================================================================
# 案 01 · 传感器网关（telemetry_hub）期望值 —— run.sh 将 source 本文件
# 现象：调度单上未登记的设备编号查表得 NULL，拉批时直接按偏移读成员
#       → SIGSEGV（exit 139），故障地址 = NULL + 成员偏移
# =============================================================================
EXPECT_EXIT=139            # SIGSEGV
STRIPPED=no
BT_GREP=(                  # 对 `gdb -batch -ex 'bt 30' -ex 'thread apply all bt 8' <bin> <core>` 输出的 egrep 断言
  'telemetry_hub\.c:[0-9]+'   # bt 崩溃帧落到业务源码行
  'read_batch'                # 崩溃函数：拉批（读续拉游标处崩溃）
)
STDERR_GREP=()             # SIGSEGV 无 glibc 横幅，程序自述均为业务输出
