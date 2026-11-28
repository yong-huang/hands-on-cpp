# 案 09 期望值（run.sh generate 时 source）——无符号案：现场只有二进制 + .debug + core
EXPECT_EXIT=134            # 未捕获异常 → terminate → abort
STRIPPED=yes               # generate 做 objcopy --only-keep-debug 分离 + strip
BT_GREP=()                 # 无符号案 bt 全是地址帧，此数组留空
STRIPPED_EXPECT='validate_order pay_gateway.cpp:37'   # addr2line 期望（实测 :37；run.sh 只锚定 源文件:行号 后缀）
STDERR_GREP=('terminate called after throwing' 'runtime_error')
