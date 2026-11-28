# =============================================================================
# 案 02 · INI 解析器（ini_parser）期望值 —— run.sh 将 source 本文件
# 现象：嵌套节 [[ 分支在下降前未消费外层 '['，同一游标反复下降 → 无限递归
#       → 栈耗尽 SIGSEGV（exit 139）；bt 千层同名帧，崩溃点在最深帧
# =============================================================================
EXPECT_EXIT=139            # SIGSEGV
STRIPPED=no
BT_GREP=(                  # 对 `gdb -batch -ex 'bt 30' -ex 'thread apply all bt 8' <bin> <core>` 输出的 egrep 断言
  'ini_parser\.c:[0-9]+'      # bt 崩溃帧落到业务源码行
  'parse_section'             # 递归函数 = 业务解析函数（千层同名帧）
  '#0 +parse_section'         # 崩溃点在最深帧：#0 就是 parse_section（新帧建立时栈已尽）
)
STDERR_GREP=()             # SIGSEGV 无 glibc 横幅，程序自述均为业务输出
