# 案 01 · 传感器网关：未登记设备的拉批指令

> 源码 `telemetry_hub.c`（遥测汇聚：注册表查设备 → 按续拉游标拉批折算工程量）

**现象**：exit 139（SIGSEGV）；stderr：无（SIGSEGV 无 glibc 横幅；崩溃前自述已打印到 stdout）

**四要素**：
- 崩溃函数：`read_batch`
- 案发行号：`telemetry_hub.c:47`（`long seq = dev->last_seq;`）
- 根因：调度单上的设备编号 `GW-0009` 未在注册表登记，`registry_find` 返回 NULL 后未判空直接传入 `read_batch`，按成员偏移访问 `dev->last_seq`（offsetof=8）——读的是 NULL+8
- 修复建议：`read_batch` 入口（或 `gather_round` 派发处）对未登记设备判空跳过并记工单，再访问成员

**证据链**（评分点）：

1. bt 定位崩溃帧（`gdb -q -batch -ex 'bt 30' <bin> core`，真实输出）：

```text
#0  0x0000aaaadbc90920 in read_batch (dev=0x0, quota=64) at answers/sources/case_01/telemetry_hub.c:47
47	    long seq = dev->last_seq;              /* 从续拉游标处起批 */
#1  0x0000aaaadbc90a2c in gather_round () at answers/sources/case_01/telemetry_hub.c:65
#2  0x0000aaaadbc90b38 in main () at answers/sources/case_01/telemetry_hub.c:81
```

   帧参数直接给出 `dev=0x0`；程序自述（崩溃前已落袋）里 `dispatch GW-0009 -> device (nil)` 与之互证。

2. si_addr 定性 —— 故障地址是"小地址"，NULL 家族指纹：

```text
$1 = 11                # si_signo = SIGSEGV
$2 = 1                 # si_code = SEGV_MAPERR（地址未映射）
$3 = (void *) 0x8      # si_addr
```

   `si_addr = 0x8 < 4096（一页）` ⇒ 基址大概率是 NULL，0x8 是结构体成员偏移。

3. 从故障地址反推肇事成员（`ptype /o device_t`）：

```text
type = struct device {
/*      0      |       8 */    char id[8];
/*      8      |       8 */    long last_seq;
/*     16      |       8 */    double scale;
/*     24      |       4 */    int channels;
/* XXX  4-byte padding   */
                               /* total size (bytes):   32 */
                             }
```

   `si_addr(0x8) = offsetof(device_t, last_seq)` —— 案发访问就是"读续拉游标"。验算：`p $_siginfo._sifields._sigfault.si_addr - (long)dev` → `$1 = (void *) 0x8`（0x8 − 0x0）。

4. 确定性：容器内 `ulimit -c unlimited && ./telemetry_hub; echo $?` 连续 3 次均 exit 139，core 均落盘（278528 字节），bt 断言逐条命中。

**评分**：崩溃函数+行号 4 分；根因 3 分；修复 2 分；证据链 1 分
