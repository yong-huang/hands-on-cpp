# 案 12 期望值（run.sh generate 时 source）
EXPECT_EXIT=134            # 死锁 3 秒 → watchdog abort
STRIPPED=no
BT_GREP=(
  'ledger_transfer\.c:[0-9]+'        # 业务帧（watchdog 与两个 worker 的行号）
  'watchdog'                         # 拍照者帧
  'worker_transfer_a'                # 互等 worker 之一（thread apply all bt 里）
  'worker_transfer_b'                # 互等 worker 之二
  'pthread_mutex_lock'               # 两个 worker 分别停在锁申请上
)
STDERR_GREP=('LEDGER-2412')
