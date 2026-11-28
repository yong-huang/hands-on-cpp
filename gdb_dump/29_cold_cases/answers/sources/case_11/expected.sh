# 案 11 期望值（run.sh generate 时 source）
EXPECT_EXIT=134            # worker 线程异常无人捕获 → 线程边界 terminate → abort
STRIPPED=no
BT_GREP=(
  'crawler_pool\.cpp:[0-9]+'         # worker 业务帧（throw 行）可回溯
  'crawl_worker'                     # 业务函数名
  'terminate'                        # 线程边界终止链
)
STDERR_GREP=('terminate called after throwing' 'runtime_error')
