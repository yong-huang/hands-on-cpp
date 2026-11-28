# 案 07 · 配置热更：noexcept 承诺被解析合同击穿

> 源码 `config_diff.cpp`（配置热更：值班帧读差异行，apply_overrides 对上层承诺 noexcept；parse_override 按解析合同对缺 '=' 的行上报 runtime_error）

**现象**：exit 134（SIGABRT）；stderr 横幅原文：

```text
terminate called after throwing an instance of 'std::runtime_error'
  what():  override line without key=value: cache.hot_rank
```

**四要素**：
- 崩溃函数：`apply_overrides`（noexcept 承诺帧被穿越 → std::terminate；异常起飞点在 `parse_override`）
- 案发行号：`config_diff.cpp:36`（`throw std::runtime_error("override line without key=value: " + line);`）
- 根因：noexcept 的热更应用路径 `apply_overrides` 逐行调用可能抛异常的 `parse_override`；staged 差异行 `cache.hot_rank` 缺 '=' 分隔符触发解析合同上报，异常试图穿越 noexcept 帧——违反承诺不找 catch、不展开栈，直接 std::terminate → abort
- 修复建议：noexcept 帧内 try/catch 兜住解析合同异常（记录后跳过该行），或把 noexcept 合同改成"可能抛"、由值班帧统一处理

**证据链**（评分点）：

1. bt 终止链——比未捕获异常案（项目 15 的两环）多三环（真实输出 #4-#14）：

```text
#4  0x0000ffff83ecd4d8 in __gnu_cxx::__verbose_terminate_handler() () from /lib/aarch64-linux-gnu/libstdc++.so.6
#6  0x0000ffff83ec0dec in __cxa_call_terminate () from /lib/aarch64-linux-gnu/libstdc++.so.6
#7  0x0000ffff83ec9964 in __gxx_personality_v0 () from /lib/aarch64-linux-gnu/libstdc++.so.6
#9  0x0000ffff83df7748 in _Unwind_RaiseException () from /lib/aarch64-linux-gnu/libgcc_s.so.1
#10 0x0000ffff83eca8fc in __cxa_throw () from /lib/aarch64-linux-gnu/libstdc++.so.6
#11 0x0000aaaae30f1c9c in parse_override (line="cache.hot_rank") at answers/sources/case_07/config_diff.cpp:36
#12 0x0000aaaae30f1e08 in apply_overrides (lines=std::vector of length 3, capacity 3 = {...}) at answers/sources/case_07/config_diff.cpp:43
#13 0x0000aaaae30f20a0 in hot_reload (staged_path=0xaaaae30f4648 "conf/override.diff") at answers/sources/case_07/config_diff.cpp:69
#14 0x0000aaaae30f2188 in main () at answers/sources/case_07/config_diff.cpp:78
```

   读法：`__cxa_throw` → `_Unwind_RaiseException` → `__gxx_personality_v0` → `__cxa_call_terminate` ——第一阶段找 handler 走到 apply_overrides 的 noexcept 边界就掉头进 terminate，**异常没有走完两阶段**。#11 业务帧 `line="cache.hot_rank"` 直接给出触发行。

2. 调用方帧完整（栈未展开的活体证据）——`frame 13` + `info locals`（真实输出）：

```text
#13 0x0000aaaae30f20a0 in hot_reload (staged_path=0xaaaae30f4648 "conf/override.diff") at answers/sources/case_07/config_diff.cpp:69
69	    apply_overrides(lines);
revision = 7
lines = std::vector of length 3, capacity 3 = {"rpc.timeout_ms=3000", "bus.buffer_slots=64", "cache.hot_rank"}
```

   若栈已展开，值班帧连同 revision/lines 早被拆掉；这里 locals 原样在读——对照 noexcept 语义（栈不展开）与项目 15（两阶段找完才 terminate，栈也未展开但链短三环）。

3. 崩溃前自述与链路对账（真实输出）：

```text
apply: rpc.timeout_ms = 3000 (timeout_ms=3000, buffer_slots=32)
apply: bus.buffer_slots = 64 (timeout_ms=3000, buffer_slots=64)
```

   前两行合法覆盖项套用成功，第三行 `cache.hot_rank` 无 '=' → `parse_override` 按合同上报 → 穿越承诺帧。#12 的 `apply_overrides` 帧归属 config_diff.cpp:43（`ConfigDiff diff = parse_override(line);`）——异常正是从这行调用的函数里起飞的。

4. 链长对账：本链 `__cxa_throw`(#10) 到业务帧(#11) 之间隔着 `_Unwind_RaiseException`/`__gxx_personality_v0`/`__cxa_call_terminate` 三环（#7-#9），对照未捕获异常案"terminate → __cxa_throw → 业务 throw 帧"两环相邻的形态——**三环是 noexcept 违反案的指纹**。

5. 确定性：容器内连续 3 次均 exit 134、core 落盘（536576 字节）；STDERR_GREP（terminate 横幅两行）与 BT_GREP 八条（含三个业务函数名 + 四个终止链帧名）逐条命中。

**评分**：崩溃函数+行号 4 分；根因 3 分；修复 2 分；证据链 1 分
