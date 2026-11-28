# 案 04 · 缓存驱逐：交付前被驱逐的零拷贝视图

> 源码 `cache_evict.cpp`（指标快照缓存：命中取 string_view 零拷贝视图 → 过期驱逐 → 交付首字节校验）

**现象**：exit 139（SIGSEGV）；stderr：无（SIGSEGV 无 glibc 横幅；崩溃前自述已打印到 stdout）

**四要素**：
- 崩溃函数：`serve_hot`
- 案发行号：`cache_evict.cpp:67`（`char head = view[0];`——读视图首字节）
- 根因：`view` 是指向条目载荷的零拷贝视图（只记 ptr/len，不持有内存）；`evict_expired` 把过期条目 erase，256KB 级载荷走 mmap 分配、free 即 munmap，页面从地址空间整体摘除——随后读视图首字节必 SIGSEGV
- 修复建议：交付校验放在驱逐之前，或条目驱逐后作废/刷新视图（如返回 `std::string` 值拷贝，或驱逐前校验、驱逐后不再触碰视图）

**证据链**（评分点）：

1. bt 定位使用行（真实输出；`operator[]` 返回引用不解引用，#0 落在调用方使用行）：

```text
#0  0x0000aaaab7dd1b14 in serve_hot (key=0xaaaab7dd4b90 "tsdb:block-3306", now=1800000000) at answers/sources/case_04/cache_evict.cpp:67
67	        char head = view[0];                  /* 载荷首字节校验 */
#1  0x0000aaaab7dd1d4c in main () at answers/sources/case_04/cache_evict.cpp:84
```

   程序自述（崩溃前已落袋）与帧对号：`evict: tsdb:block-3306 (payload 262170 bytes, expired 1 ago)` 之后才去读 `view[0]`。

2. 视图 (ptr,len) 二元组 —— 长度 ≥128KB 是 mmap 分配的前提（真实输出）：

```text
$1 = <error: Cannot access memory at address 0xffff894df010>
$2 = 0xffff894df010
$3 = 262170
```

   `view._M_str = 0xffff894df010`、`view._M_len = 262170`；与程序自述 `view (ptr=0xffff894df010, len=262170)` 同一运行完全一致。`len ≥ 131072（128KB）` ⇒ 载荷走 mmap；`$1` 连 pretty-printer 都读不动内存——悬垂当场实锤。

3. `info proc mappings` 对账 —— 视图指向的地址不在任何映射区间（22 行区间逐一核对，真实结果）：

```text
mapping rows: 22
(ptr 0xffff894df010 不在映射表任何行)
```

   mmap 堆块 free 即 munmap：载荷页已从进程地址空间摘除，视图成了指进"地址空洞"的野指针——与项目 9 的小 string UAF（free 后页仍映射，时崩时不崩）的分界就在这里。

4. `strings -t x core` 找回运行期标记副本 —— 悬垂 ≠ 没指向过（真实输出）：

```text
CACHESNAP-3306 copies in core: 2479
   11ce CACHESNAP-3306 | sampl
  17326 CACHESNAP-3306 | sample 0123456789 abcdefghij padding
  173a6 CACHESNAP-3306 | sample 0123456789 abcdefghij padding
```

   完整标记编译期不存在于二进制（.rodata 只有 `%s-%04d` 格式串，`strings <bin>` 验证无此标记）——core 里 2479 处副本全部来自运行期造载荷的堆缓冲：mmap 大块已 munmap 不可见，命中的是倍增扩容留下的 <128KB 中间副本（free 不清零、主堆页仍映射、core 整页拓印）。

5. 确定性：容器内连续 3 次均 exit 139、core 落盘（1056768 字节），bt 断言逐条命中；每次运行的视图 ptr（0xffffb3eff010 / 0xffff87a6f010 / 0xffff894df010）与程序自述双向一致且均不在映射表——mmap 路径保证必崩。

**评分**：崩溃函数+行号 4 分；根因 3 分；修复 2 分；证据链 1 分
