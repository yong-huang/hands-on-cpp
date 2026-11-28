# =============================================================================
# 案 04 · 缓存驱逐（cache_evict）期望值 —— run.sh 将 source 本文件
# 现象：命中条目先取零拷贝视图（string_view 只记 ptr/len），过期驱逐把条目
#       erase → ≥128KB 载荷走 mmap、free 即 munmap → 读视图 SIGSEGV（exit 139）。
#       视图指向的地址从进程映射表里整体消失，对账即悬垂实锤。
# =============================================================================
EXPECT_EXIT=139            # SIGSEGV
STRIPPED=no
BT_GREP=(                  # 对 `gdb -batch -ex 'bt 30' -ex 'thread apply all bt 8' <bin> <core>` 输出的 egrep 断言
  'cache_evict\.cpp:[0-9]+'   # bt 崩溃帧落到业务源码行
  'serve_hot'                 # 崩溃函数：命中交付（读视图首字节处崩溃）
  'tsdb:block-3306'           # 崩溃帧参数里挂着业务 key —— 案发条目对号入座
)
STDERR_GREP=()             # SIGSEGV 无 glibc 横幅，程序自述均为业务输出
