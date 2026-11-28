# 案 09 · 支付网关（pay_gateway，无符号案）

**现象**：exit 134（SIGABRT）；stderr 横幅：

```text
terminate called after throwing an instance of 'std::runtime_error'
  what():  PAYGATE-3312 order=PAYGATE-3312-PO1003 amount=673000 exceeds daily_limit=500000
```

**四要素**：
- 崩溃函数：`validate_order`（经 `__cxa_throw → std::terminate → abort` 链终止）
- 案发行号：`pay_gateway.cpp:37`（throw 语句）
- 根因：单笔额度校验对超限订单抛出 `runtime_error`，审批流水线 `review_and_settle` 与 `main` 均无 catch——异常沿调用栈无人接住，直达 `std::terminate → abort`
- 修复建议：在结算入口（`review_and_settle` 调用方）捕获策略类异常，转为"拒绝该单 + 记录"的业务流；校验异常不应逃逸出网关边界

**证据链**（评分点）：
1. 现场无符号形态：`gdb -q -batch -ex 'bt 16' pay_gateway core` —— libc/libstdc++ 帧有名（动态符号表未被 strip），用户帧全是 `?? ()`：

```text
#3  __GI_abort () at ./stdlib/abort.c:79
#4  __gnu_cxx::__verbose_terminate_handler() () from /lib/aarch64-linux-gnu/libstdc++.so.6
#6  std::terminate() () from /lib/aarch64-linux-gnu/libstdc++.so.6
#7  __cxa_throw () from /lib/aarch64-linux-gnu/libstdc++.so.6
#8  0x0000aaaac7ab23c4 in ?? ()          ← 用户帧，待破译
#9  0x0000aaaac7ab2508 in ?? ()
#10 0x0000aaaac7ab260c in ?? ()
```

2. addr2line 直译：先从 `info proc mappings` 取加载基址（如 0xaaaab9a00000），对 bt 各帧地址做 `PC - 基址` 换算后直译（路径前缀随挂载而变，行号恒定）：

```text
0x0000aaaab9a023c4 → validate_order(...) pay_gateway.cpp:37    ← 案发行
0x0000aaaab9a02508 → review_and_settle(...) pay_gateway.cpp:50
0x0000aaaab9a0260c → main pay_gateway.cpp:62
```

3. add-symbol-file 恢复符号：`gdb -batch -ex 'add-symbol-file -o <基址> pay_gateway.debug' -ex 'bt 12'`（gdb 15 的 PIE 正确形式），用户帧带名带参：

```text
#8  (anonymous namespace)::validate_order (order=..., daily_limit=500000) at pay_gateway.cpp:37
```

4. 遗言挖掘：`strings -t x core | grep "PAYGATE-3312 order="` —— 动态拼接的完整异常消息在堆上有运行期副本（文件偏移 0x176e8 处）：

```text
  176e8 PAYGATE-3312 order=PAYGATE-3312-PO1003 amount=673000 exceeds daily_limit=500000
```

5. stderr 的 terminate 横幅与 what() 原文（对照 bt 的回溯点互相印证）。

**评分**：崩溃函数 + 行号 4 分；根因 3 分；修复 2 分；证据链 1 分（addr2line 或 add-symbol-file 任一破译即算证据链成立）
