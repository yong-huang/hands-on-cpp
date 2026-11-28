# 案 10 期望值（run.sh generate 时 source）
EXPECT_EXIT=139            # 虚调用跳进垃圾地址 → SIGSEGV IADDR
STRIPPED=no
BT_GREP=(
  'in \?\? \(\)'                     # bt #0：跳进垃圾代码地址，无名帧
  'sprite_scene\.cpp:[0-9]+'         # 调用方帧可回溯
  'tick_scene'                       # 业务调用函数名
)
STDERR_GREP=()
