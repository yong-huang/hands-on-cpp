# =============================================================================
# 案 05 · 事件总线（event_bus）期望值 —— run.sh 将 source 本文件
# 现象：行情会话收盘释放 256KB 快照缓冲（整块映射、释放即整段归还内核），
#       盘后补偿窗口把晚到行情派发给仍在册的订阅回调——回调把事件序号
#       盖到快照头部，写进已归还内核的地址 → SIGSEGV（exit 139）。
#       bt 经 std::function 的 _M_invoke 跳板帧回到业务行；
#       si_addr = 闭包成员（被捕获的快照引用）= 崩前自述的缓冲基址。
# =============================================================================
EXPECT_EXIT=139            # SIGSEGV
STRIPPED=no
BT_GREP=(                  # 对 `gdb -batch -ex 'bt 30' -ex 'thread apply all bt 8' <bin> <core>` 输出的 egrep 断言
  'event_bus\.cpp:[0-9]+'   # bt 崩溃帧落到业务源码行（回调体盖章行）
  'dispatch'                # 崩溃函数链：EventBus::dispatch 派发晚到行情
  '_M_invoke'               # std::function 跳板帧——证明是回调不是直调
)
STDERR_GREP=()             # SIGSEGV 无 glibc/terminate 横幅，自述均为业务输出
