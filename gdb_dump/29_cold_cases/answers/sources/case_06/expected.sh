# =============================================================================
# 案 06 · 连接池（conn_pool）期望值 —— run.sh 将 source 本文件
# 现象：同一条 new 出的连接被接管两回（池登记簿一份 + 借出 RAII 守卫一份），
#       请求收尾守卫先回收一回（成功入 tcache），停机清登记簿再回收同一块
#       → glibc 检测 double free → abort（exit 134），stderr 含 glibc 横幅。
#       无符号案：现场只有 <conn_pool>、<conn_pool>.debug、core，
#       裸 bt 用户帧全为 ?? ()；用 addr2line -e .debug 破译案发行。
# =============================================================================
EXPECT_EXIT=134            # SIGABRT（glibc double free 检测 → abort）
STRIPPED=yes               # 无符号案：generate 阶段 objcopy 分离 + strip
BT_GREP=()                 # 无符号案此数组留空（现场 bt 无用户符号可断言）
STRIPPED_EXPECT='close_all() /work/gdb_dump/29_cold_cases/answers/sources/case_06/conn_pool.cpp:61'
                           # addr2line -e conn_pool.debug -f -C <PC-基址> 期望译出
                           # "ConnectionPool::close_all() .../conn_pool.cpp:61"（行表取相邻行；
                           # gdb 帧归属 60 行 = roster_.clear() 回收动作行）
STDERR_GREP=(              # 对 stderr 的 egrep 断言：glibc 天然横幅
  'double free detected in tcache'
)
