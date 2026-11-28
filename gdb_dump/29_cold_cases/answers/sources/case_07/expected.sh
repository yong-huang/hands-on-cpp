# =============================================================================
# 案 07 · 配置热更（config_diff）期望值 —— run.sh 将 source 本文件
# 现象：noexcept 承诺的热更应用路径 apply_overrides 调用可能抛异常的
#       parse_override（staged 差异行缺 '=' 分隔符，按解析合同上报
#       runtime_error）→ 异常试图穿越 noexcept 帧 → std::terminate
#       → abort（exit 134），stderr 含 terminate 天然横幅。
#       bt 链比未捕获异常案多三环（__cxa_throw → _Unwind_RaiseException
#       → __gxx_personality_v0 → __cxa_call_terminate），且栈未展开：
#       调用方 hot_reload 帧完整保留，locals 可读。
# =============================================================================
EXPECT_EXIT=134            # SIGABRT（terminate → abort）
STRIPPED=no
BT_GREP=(                  # 对 `gdb -batch -ex 'bt 30' -ex 'thread apply all bt 8' <bin> <core>` 输出的 egrep 断言
  'config_diff\.cpp:[0-9]+'   # bt 业务帧落到源码行（throw 行 / 套用行 / 值班行）
  'apply_overrides'           # noexcept 承诺帧
  'parse_override'            # 异常起飞帧
  'hot_reload'                # 调用方帧（栈未展开的活体证据）
  '__cxa_throw'               # 终止链：throw 入口
  '_Unwind_RaiseException'    # 终止链：两阶段找 handler
  '__gxx_personality_v0'      # 终止链：personality 判定
  '__cxa_call_terminate'      # 终止链：noexcept 破防 → terminate
)
STDERR_GREP=(              # terminate 天然横幅（两行）
  'terminate called after throwing an instance of'
  'std::runtime_error'
)
