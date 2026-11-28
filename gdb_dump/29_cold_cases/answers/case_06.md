# 案 06 · 连接池【无符号】：同一连接回收两回

> 源码 `conn_pool.cpp`（数据库连接池：dial 后登记进登记簿统一保管；借出合同 = 请求线程用 RAII 守卫持有、守卫析构即归还；停机 close_all 清空登记簿逐条回收）
> 现场：`conn_pool`（stripped）、`conn_pool.debug`（分离符号）、`core` —— 裸 bt 用户帧全是地址

**现象**：exit 134（SIGABRT）；stderr 横幅原文：

```text
free(): double free detected in tcache 2
```

**四要素**：
- 崩溃函数：`ConnectionPool::close_all`（经登记簿 `roster_.clear()` 析构链落入 glibc 检测）
- 案发行号：`conn_pool.cpp:60`（`roster_.clear();`——登记簿统一回收；gdb 帧归属 60 行，addr2line 行表取相邻 61 行）
- 根因：同一条 `new Connection` 被接管两回——登记簿 `roster_.emplace_back(conn)` 接管一份（池负责回收），借出方 RAII 守卫 `std::unique_ptr<Connection> guard(lease)` 又接管一份；请求收尾守卫先回收一回（块入 tcache），停机 `roster_.clear()` 对同一块再回收 → glibc tcache key 检测 double free → abort
- 修复建议：所有权只能写一份——池登记入册就不再把释放权交给借出方（借出还 `Connection&`/裸借用），或归还时从登记簿摘除该条目

**证据链**（评分点）：

1. **无符号现状**：裸 bt 的 libc/libstdc++ 帧有名（动态符号不受 strip 影响），用户帧全是 `?? ()`（真实输出，#5-#16）：

```text
#5  0x0000ffffa7f81fdc in malloc_printerr (str=str@entry=0xffffa80500f8 "free(): double free detected in tcache 2") at ./malloc/malloc.c:5775
#6  0x0000ffffa7f844fc in _int_free (av=0xffffa80a0a50 <main_arena>, p=p@entry=0xaaaad27e62a0, have_lock=have_lock@entry=0) at ./malloc/malloc.c:4541
#7  0x0000ffffa7f86e68 in __GI___libc_free (mem=<optimized out>) at ./malloc/malloc.c:3398
#8  0x0000aaaac188194c in ?? ()
#9  0x0000aaaac18813f0 in ?? ()
#10 0x0000aaaac1882224 in ?? ()
#13 0x0000aaaac1881870 in ?? ()
#14 0x0000aaaac1881344 in ?? ()
#15 0x0000aaaac1881154 in ?? ()
#16 0x0000aaaac1880e30 in ?? ()
```

   glibc 横幅消息与 bt #5 的 `str` 参数同源——**定性：对同一块内存的第二次 free**。#8-#16 九帧全无名：这就是 C++ 回收链（default_delete → ~unique_ptr → vector::clear → close_all → main）被 strip 后的样子。`file conn_pool` 确认 `stripped`、与 `conn_pool.debug` 同 BuildID（513a1b52…）。

2. **破译一步 · addr2line 直译 PC**：先取加载基址（`info proc mappings` 里本二进制首个映射区起点 `0xaaaac1880000`，PIE 需把帧 PC 减去基址换算回链接期 vaddr），再对 `.debug` 翻译各帧（真实输出摘录）：

```text
0x0000aaaac1880e30 -> main /work/gdb_dump/29_cold_cases/answers/sources/case_06/conn_pool.cpp:85
0x0000aaaac1881154 -> ConnectionPool::close_all() /work/gdb_dump/29_cold_cases/answers/sources/case_06/conn_pool.cpp:61
0x0000aaaac1881344 -> std::vector<std::unique_ptr<Connection, ...>, ...>::clear() /usr/include/c++/13/bits/stl_vector.h:1606
0x0000aaaac18813f0 -> std::unique_ptr<Connection, std::default_delete<Connection> >::~unique_ptr() /usr/include/c++/13/bits/unique_ptr.h:405
0x0000aaaac188194c -> std::default_delete<Connection>::operator()(Connection*) const /usr/include/c++/13/bits/unique_ptr.h:100
```

   九个 ?? 帧一次定性：登记簿 clear → unique_ptr 析构 → default_delete → libc free 链。案发帧 = `ConnectionPool::close_all()`，回收动作 `roster_.clear()` 在 conn_pool.cpp:60（addr2line 行表取相邻 61 行）。

3. **破译二步 · add-symbol-file 挂回符号**：PIE 下须用 `-o <基址>` 把分离符号整体平移到现场基址（直接 `add-symbol-file <file> <基址>` 会把 .text 放错、符号不恢复——实测）。挂回后 bt 全链带名（真实输出 #15-#17）：

```text
#15 0x0000aaaac1881344 in std::vector<std::unique_ptr<Connection, std::default_delete<Connection> >, std::allocator<std::unique_ptr<Connection, std::default_delete<Connection> > > >::clear (this=0xffffd212f010) at /usr/include/c++/13/bits/stl_vector.h:1606
#16 0x0000aaaac1881154 in ConnectionPool::close_all (this=0xffffd212f010) at answers/sources/case_06/conn_pool.cpp:60
#17 0x0000aaaac1880e30 in main () at answers/sources/case_06/conn_pool.cpp:84
```

   84 行 = `pool.close_all();`——停机清登记簿是第二回回收的发起方。

4. **双重回收的运行期自述**：第一次回收干净、第二次对象内存已被 tcache 元数据覆盖（真实输出摘录）：

```text
  recycle: connection to db-primary:5432 closed (fd=7)      ← 守卫归还（第一次，成功入 tcache）
pool: shutting down, recycling 1 connections
  recycle: connection to
 closed (fd=-1431492634)                                    ← 登记簿回收（第二次）：peer/fd 已是 tcache next/key 乱码
```

   同一对象析构两回、第二回字段已烂——与 `dial: ... obj @0xaaaad27e62b0` 和 bt #6 的 `p=0xaaaad27e62a0`（块头=对象-16）对账吻合。

5. 确定性：容器内连续 3 次均 exit 134、core 落盘（540672 字节）；STRIPPED_EXPECT（`close_all() .../conn_pool.cpp:61`）在 addr2line 破译输出中 grep -F 命中；小对象（64B）走 tcache 路径，第二次 free 当场被检测，不赌运气。

**评分**：崩溃函数+行号 4 分；根因 3 分；修复 2 分；证据链 1 分
