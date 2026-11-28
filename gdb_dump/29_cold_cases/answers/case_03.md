# 案 03 · 日志轮转：清单上报时引爆的段路径缓冲

> 源码 `log_rotate.c`（日志轮转：盘点旧段 → 拼接归档段路径 → 向归档清单上报 → 收尾）

**现象**：exit 134（SIGABRT）；stderr 横幅原文：`malloc(): corrupted top size`

**四要素**：
- 崩溃函数：`report_manifest`（glibc abort 链顶是 `_int_malloc` 内的堆顶检测）
- 案发行号：`log_rotate.c:61`（`strcat(path, stamp);`——首个越出容量的写点）
- 根因：24 字节容量的段路径缓冲被拼到 32 字节，越过容量 8 字节，正好落在相邻堆顶 chunk 的 size 记账字段上——写点当时无症状，之后 `report_manifest` 取清单缓冲的 `malloc` 清点堆顶时才发现记账已被改写，glibc abort
- 修复建议：路径拼接改用 `snprintf(path, PATH_CAP, "%s/archive-%06ld%s", g_log_dir, seq, g_suffix)`（拼接后校验长度），缓冲容量按最长段路径给定

**证据链**（评分点）：

1. `bt 30` —— glibc abort 链 + 两层结论同框（真实输出）：崩溃帧 `report_manifest`（malloc 引爆点）与案发帧 `rotate_stage`（写点所在函数，仍在栈上）同在一条栈里：

```text
#3  0x0000ffff98887e00 in __GI_abort () at ./stdlib/abort.c:79
#4  0x0000ffff98892ac4 in __libc_message_impl (fmt=fmt@entry=0xffff989434c68 "%s\n") at ../sysdeps/posix/libc_fatal.c:134
#5  0x0000ffff98891fdc in malloc_printerr (str=str@entry=0xffff98960638 "malloc(): corrupted top size") at ./malloc/malloc.c:5775
#6  0x0000ffff9889581c in _int_malloc (av=av@entry=0xffff989b0a50 <main_arena>, bytes=bytes@entry=64) at ./malloc/malloc.c:4447
#7  0x0000ffff988966ac in __GI___libc_malloc (bytes=64) at ./malloc/malloc.c:3328
#8  0x0000aaaaad6b0bbc in report_manifest (path=0xaaaae72612a0 "/log/telemetry/archive-123456.gz", bytes=134221824) at answers/sources/case_03/log_rotate.c:48
#9  0x0000aaaaad6b0cd8 in rotate_stage (seq=123456, bytes=134221824) at answers/sources/case_03/log_rotate.c:64
#10 0x0000aaaaad6b0da4 in rotate_round (seq=123456, bytes=134221824) at answers/sources/case_03/log_rotate.c:78
#11 0x0000aaaaad6b0df4 in main () at answers/sources/case_03/log_rotate.c:86
```

   第一层结论：崩溃在 `report_manifest` 的 `malloc(64)`（glibc 检测 `corrupted top size`）；第二层结论（真凶写点）要靠下面的堆元数据对账。

2. 案发帧 locals —— 拿到真凶的写指针（`f 9` + `p/x (unsigned long)path`，真实输出）：

```text
#9  0x0000aaaaad6b0cd8 in rotate_stage (seq=123456, bytes=134221824) at answers/sources/case_03/log_rotate.c:64
64	    report_manifest(path, bytes);         /* 清单上报：临时缓冲从这里取 */
$1 = 0xaaaae72612a0
```

   注意 `rotate_stage` 的"当前行"是第 64 行（上报调用）——案发行不在 bt 的当前行里，要用写指针往下挖。

3. 堆块全景 —— `x/16gx path-16`：path 块头 `size=0x21`（可用 24 字节、恰在堆顶前），紧邻的 top 块 size 字段已被段路径尾巴占据（真实输出）：

```text
0xaaaae7261290:	0x0000000000000000	0x0000000000000021
0xaaaae72612a0:	0x6c65742f676f6c2f	0x612f797274656d65
0xaaaae72612b0:	0x312d657669686372	0x7a672e3635343332
0xaaaae72612c0:	0x0000000000000000	0x0000000000000000
...
```

   `0xaaaae72612b8`（= `path+24`）处的 `0x7a672e3635343332` 就是 top 块被改写的 size：按小端拆开正是 ASCII `"23456.gz"` —— 3.4×10^16 远超堆 `system_mem`。

4. 对账定罪 —— `x/2gx path+16` + `x/s path+24`（真实输出）：

```text
0xaaaae72612b0:	0x312d657669686372	0x7a672e3635343332
0xaaaae72612b8:	"23456.gz"
```

   `"23456.gz"` 与帧里完整段路径 `"/log/telemetry/archive-123456.gz"` 的尾巴逐字相同——记账字段里躺着"谁写的"：`rotate_stage` 里越过 24 字节容量的 strcat 链（首个越界写 = 第 61 行 `strcat(path, stamp)`，段序号第 2 位 '2' 起落进 size 字段，第 62 行把尾巴补成 `"23456.gz"`）。

5. 确定性：容器内连续 3 次均 exit 134、core 落盘（417792 字节）、stderr 横幅同为 `malloc(): corrupted top size`，bt 断言逐条命中（glibc 2.39，检测点实测校准）。

**评分**：崩溃函数+行号 4 分；根因 3 分；修复 2 分；证据链 1 分
