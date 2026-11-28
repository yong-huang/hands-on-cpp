# 案 08 · 订单簿：竞价后仍按旧游标结算

> 源码 `order_book.cpp`（限价挂单簿：开盘 3000 档入簿（192KB 缓冲走大块映射）；收盘集合竞价 erase 1200 档市价单、游标停约定档位；清仓收缩归还闲置容量；盘后结算从游标档位续跑）

**现象**：exit 139（SIGSEGV）；stderr：无（SIGSEGV 无 glibc/terminate 横幅；崩溃前自述已打印到 stdout）

**四要素**：
- 崩溃函数：`settle_from`
- 案发行号：`order_book.cpp:71`（结算 printf 读 `cursor->id`——旧游标解引用）
- 根因：撮合游标是 `erase` 之前停在旧缓冲上的迭代器；`book.erase(...)` 使其后迭代器失效（左移），随后 `shrink_to_fit()` 按存活挂单数重新落位——旧 192KB 缓冲整块归还内核（大块映射 free 即 munmap）；盘后结算仍按约定从旧游标读首笔挂单 → 解引用已撤销的映射 → 必崩
- 修复建议：erase 返回新起点并用它刷新游标（或改存下标/挂单号，结算前经容器重新定位），簿收缩后不得再持有任何旧迭代器

**证据链**（评分点）：

1. bt 定位——崩溃在旧游标解引用行（真实输出）：

```text
#0  0x0000aaaad7da10dc in settle_from (cursor=...) at answers/sources/case_08/order_book.cpp:71
71	                (unsigned long long)cursor->id, cursor->side,
#0  0x0000aaaad7da10dc in settle_from (cursor=<error reading variable: Cannot access memory at address 0xffffb89c0410>) at answers/sources/case_08/order_book.cpp:71
#1  0x0000aaaad7da11b0 in main () at answers/sources/case_08/order_book.cpp:84
```

   第二段 bt 里 gdb 连游标指向的挂单都读不动了（pretty-printer 解引用报 Cannot access）——游标指向的地址已不在进程地址空间。

2. 三证同址：自述基址 + 2000 档×64B = 旧游标 = si_addr（真实输出）：

```text
book: 3000 resting orders, buffer 192000 bytes @0xffffb89a1010     ← 开盘自述（旧缓冲基址）
== 旧游标 _M_current = 0xffffb89c0410                              ← p/x cursor._M_current
== si_addr = 0xffffb89c0410                                        ← 故障地址
== 期望游标地址 = 基址 + 2000*64 = 0xffffb89c0410
```

   `0xffffb89a1010 + 2000×64 = 0xffffb89c0410`——游标就是旧缓冲第 2000 档；崩溃读的正是那一档的挂单号字段。

3. 旧缓冲已释放的对账（真实输出）：

```text
0xffffb89c0410:	Cannot access memory at address 0xffffb89c0410      ← x/4gx 直读旧游标
映射区间行数: 22
旧游标 0xffffb89c0410 不在任何映射区间（旧缓冲已归还内核）           ← info proc mappings 22 行区间逐一核对
```

   对照项目 14 的扩容失效：erase 本身不搬缓冲（读旧游标只拿到左移后的邻居、不崩）；**致命一击是 shrink 的重新落位把 mmap 大块整段 munmap**——192KB ≥ 128KB 阈值保证释放即归还内核，崩与不崩不赌运气。

4. stdout 时序——失效点（erase）与崩点（结算）分离（真实输出摘录）：

```text
auction: cursor parked at slot 2000 (order #902000 B 104.00 x15)   ← 游标停位时读得动（缓冲还活着）
auction: 1200 fills swept out, 1800 resting                        ← erase 出簿（游标失效点）
close: idle capacity returned, buffer at 1800 slots                ← 收缩归还旧缓冲（必崩前提）
settle: resuming at parked cursor                                  ← 结算仍按旧游标续跑（崩点）
```

5. 确定性：容器内连续 3 次均 exit 139、core 落盘（724992 字节）；BT_GREP（`order_book\.cpp:[0-9]+` / `settle_from`）逐条命中；mmap 路径保证每次运行同形崩溃，仅地址随 ASLR 变化。

**评分**：崩溃函数+行号 4 分；根因 3 分；修复 2 分；证据链 1 分
