# =============================================================================
# 案 08 · 订单簿（order_book）期望值 —— run.sh 将 source 本文件
# 现象：整簿 3000 档挂单（192KB 缓冲，走大块映射）；收盘集合竞价把
#       1200 档市价单 erase 出簿，撮合游标停在约定档位；清仓收缩把
#       旧缓冲整块归还内核；盘后结算仍按约定从游标档位读首笔挂单
#       → 解引用已归还的旧缓冲 → SIGSEGV（exit 139）。
#       崩溃点在结算读 cursor->id 行；自述基址+2000 档×64B = 旧游标
#       = si_addr，x 直读报 Cannot access，映射表对账无此区间。
# =============================================================================
EXPECT_EXIT=139            # SIGSEGV
STRIPPED=no
BT_GREP=(                  # 对 `gdb -batch -ex 'bt 30' -ex 'thread apply all bt 8' <bin> <core>` 输出的 egrep 断言
  'order_book\.cpp:[0-9]+'   # bt 崩溃帧落到业务源码行（结算读游标行）
  'settle_from'              # 崩溃函数：盘后结算从游标续跑
)
STDERR_GREP=()             # SIGSEGV 无 glibc/terminate 横幅，自述均为业务输出
