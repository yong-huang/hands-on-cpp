# 14 · 迭代器失效：erase 左移与扩容搬移

> 迭代器失效是 STL 崩溃的头号来源，两种失效机理完全不同：erase（删除指定位置的元素）让被删点之后的迭代器**集体左移一格**（静默错位），push_back 扩容让**整个存储搬新家**（旧地址一次性报废）。本实验把 vector 撑到 mmap（内存映射——向内核申请独立内存区的机制）级别让两种失效都确定性引爆。
>
> core 断案时还挖出一个通用坑：libstdc++ 的 pretty-printer（gdb 自动加载的 STL 显示插件）会自动解引用迭代器显示——读失效迭代器要先绕过它。

## Background

STL 容器的迭代器（iterator，遍历容器的指针式对象）不是免费的抽象：vector 的迭代器本质是裸指针，指向一段连续存储。容器的写操作会移动或释放那段存储——之后任何旧迭代器都在指向"已经不是你以为的东西"。

项目 9 的 UAF（use-after-free，释放后使用）是堆块被 free 后使用；迭代器失效是它的 STL 日常版：存储被 erase 左移踩乱（数据还在，值全错一位）、被扩容搬移后整体报废（旧地址直接失效）。

gdb 断案时本案的 bt（backtrace，gdb 回溯调用链的命令）反而极简：崩点就是自己的业务行（#0 main），不需要穿帧——13 篇 assert 案里 libstdc++ 的 `__glibcxx_assert_fail` 帧在这里不存在，因为引爆点是 main 里的一次普通解引用。

真正的 gdb 障碍在 print（pretty-printer 解引用失效地址），见 How It Works。

## What

vector 的两条失效规则：

| 操作 | 失效范围 | 机理 | 静默还是崩溃 |
|:---|:---|:---|:---|
| `erase(pos)`（删除 pos 处的元素） | pos 及之后全部左移一格 | 元素前移覆盖 | 静默：读到左移后的旧邻居 |
| `push_back` / `insert` 触发扩容 | 全部失效 | 存储整体搬新家，旧块归还 | 大块 munmap 后必崩 |

可以把失效想成搬家与拆墙：erase 是"队列里有人离队，后面的人集体往前站一位"——你记的那个位置现在站着别人（静默错位）；扩容是"整栋楼搬迁，旧楼拆除"——旧门牌（旧迭代器）彻底报废。但和搬家不同的是，旧楼拆除后连门牌指向的土地都归还了，踩上去就是 SIGSEGV（段错误信号）。

本实验把 vector 撑到 160KB（超过 glibc 的 128KB mmap 阈值——glibc 判断一块内存走堆内切分还是走独立映射的门槛；超过后 free 直接 munmap，撤销映射、把页归还内核，项目 5/9 的老朋友）：这样的存储 free 时直接 munmap——两种失效都从"赌运气"变成"必崩"。

两案的证据流：

![迭代器失效两案：erase 左移静默错位、扩容搬移旧块报废，bt 与 it._M_current 取证](images/iter_fail.svg)

上图怎么读：上两条泳道各走一条失效路径——案 E 沿"erase 左移（静默）→ 掏空并 shrink（munmap）→ 解引用旧地址"；案 G 沿"扩容搬移 → 旧块报废 → 解引用"。取证三件套汇入修复分向：erase 用返回值接新起点，扩容先 reserve。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/14_iter_invalidate/images/iter_fail.html)
> （或本地打开 [`images/iter_fail.html`](images/iter_fail.html)）。

## When to Use

三件事发生时，本案的两案对照直接用：

- bt 崩点在业务循环的 `*it` 上，且该循环里有 erase/push_back——先查失效规则表
- "遍历中删元素"的代码评审——用本案演示"边遍历边删"的正确姿势（`it = v.erase(it)`）
- 崩溃随机性困扰（有时崩有时不崩）——mmap 阈值视角把随机性变成可解释的规模问题

什么时候不需要：list/set/map 的迭代器失效规则不同（erase 只失效被删元素，其他迭代器安然无恙）——本表的规则是 vector 专属；跨容器要查各容器的文档。

| 操作 | vector | list/set/map |
|:---|:---|:---|
| erase(pos) | pos 及之后全部失效 | 仅 pos 失效 |
| 扩容 | 全部失效 | 无扩容概念（节点式存储） |
| 正确姿势 | `it = v.erase(it)` | `it = c.erase(it)` 同款 |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器。

**第一步：两案各自真实崩溃**（`./run.sh crash`）：

```text
=====> [crash] 两案各自真实崩溃：erase 失效(139) / 扩容失效(139)
  ...（bash 两行 Segmentation fault (core dumped) 播报，略）...
  ✅ erase：exit 139，core 落盘
  ---- erase 案的程序自述（崩前） ----
  │ v: size=0 data=(nil)
  │ erase 后: *it = 11（it 未更新——读到的是左移后的旧邻居）
  │ 掏空并 shrink 后: data=(nil)（存储已归还内核）
  ---- grow 案的程序自述（崩前） ----
  │ v: size=0 data=(nil)
  │ 扩容前: data=0xffff95cde010 *it=10
  │ 扩容后: data=0xffff95c5d010（已搬家，旧块已归还内核）
```

诚实预期：自述里的地址每次运行不同（ASLR）；"erase 后 *it = 11"的 11 是左移后的旧邻居值。

原 it 指向 10，erase 掉 begin 后 it 位置的值变成 11——这一行就是静默错位的现场演示；两案的地址类数值每次运行会变，"左移一格"与"整体搬移"的模式稳定。

**第二步：core 断案——旧指针与新 data 的对账**（`./run.sh analyze`）：

```text
=====> [analyzeE] erase 案：bt 定位解引用行，print it._M_current 取出 it 攥着的旧地址
  │ ...（gdb 载入 core 的前导 4 行，完整见 logs/analyzeE.txt；同一 #0 由启动信息与 bt 各打一次，重复行保留；36 行源码回显与重复 #0 均仅在 logs/analyzeG.txt 保留）...
  │ Program terminated with signal SIGSEGV, Segmentation fault.
  │ #0  0x0000aaaac9350e80 in main (argc=2, argv=0xffffe861c478) at iter_fail.cpp:25
  │ 25	        printf("*it = %d\n", *it);          /* ← 崩溃点：旧迭代器指向已撤销的映射 */
  │ $1 = (int *) 0xffff89ece038
  │ $2 = (std::_Vector_base<int, std::allocator<int> >::pointer) 0x0
  │ ✅ erase 案取证细节：print it 会报 cannot access（pretty-printer 试图解引用旧地址）——用 it._M_current 直读裸指针
  ✅ erase 案：it 攥着的旧地址已取出——它指向的堆内存已被掏空（info locals 里 it 直接显示会报错，同一机理）

=====> [analyzeG] grow 案：扩容搬移后解引用旧地址，两代 data 地址对比
  │ ...（gdb 载入 core 的前导 4 行，完整见 logs/analyzeG.txt；同一 #0 由启动信息与 bt 各打一次，重复行保留；36 行源码回显与重复 #0 均仅在 logs/analyzeG.txt 保留）...
  │ #0  0x0000aaaad6470f6c in main (argc=2, argv=0xfffff58d08f8) at iter_fail.cpp:36
  │ $1 = (int *) 0xffff95cde038
  │ $2 = (std::_Vector_base<int, std::allocator<int> >::pointer) 0xffff95c5d010
  ✅ grow 案：data 从 0xffff95cde010 搬到 0xffff95c5d010 —— $1 恰为旧 data + 0x28，失效实锤
```

诚实预期：崩溃行号（iter_fail.cpp:25/36）稳定；it 的旧地址与两代 data 地址每次运行不同；`$2 = ... 0x0` 的 0x0 稳定（vector 已清空）。

同一次运行内的对账关系稳定：analyzeG 的 `$1 = 扩容前 data + 0x28`（it 在第 10 格，int 4 字节 ×10）。取证里有两个"第一次见"的现象，见下一节——它们本身就是本实验的核心发现。

## How It Works

### 手动断案：pretty-printer 的坑与裸指针取证

对 erase 案的 core 手动走一遍（transcript 逐字来自真实会话；地址每次运行不同）。容器里执行 `gdb -q build/iter_fail cores/erase/core`，bt 定位后直接 `print it`：

```text
(gdb) print it
$1 = <error reading variable: Cannot access memory at address 0xffff96dce038>
(gdb)
```

print 的报错也占一个 `$` 编号——继续敲，后续成功输出从 `$2` 起编。

意外但合理：libstdc++ 的 pretty-printer（gdb 自动加载的 STL 显示插件）把迭代器打印成"它指向的值"——为了显示它不惜解引用，而旧地址的页已被 munmap，gdb 自己也读不动。**失效迭代器连调试器都没法"温柔地"看**。绕过姿势是直读裸指针成员。

libstdc++ 的 vector 迭代器是个只裹一根指针的小对象（`_M_current` 就是那根指针），vector 本体在 `_M_impl` 下挂三根指针（`_M_start`/`_M_finish`/`_M_end_of_storage`）：



```text
(gdb) print it._M_current
$2 = (int *) 0xffff96dce038
(gdb) print v._M_impl._M_start
$3 = (std::_Vector_base<int, std::allocator<int> >::pointer) 0x0
(gdb)
```

两个裸成员讲完整个故事：`it._M_current = 0xffff96dce038`——旧迭代器还攥着失效前的地址（落在已 munmap 的旧存储区）。

`v._M_impl._M_start = 0x0`——vector 本体已清空归零。**同一个容器，旧迭代器看过去是"已拆除的家"，本体看过去是"空地"**——失效的本质就是这两个视角的落差。

### 案 G 的对账：两代 data 地址

grow 案的自述打印了扩容前后的 data 指针（`0xffff95cde010` → `0xffff95c5d010`）：旧块（此刻 capacity 65536 个 int = 256KB，装着 40000 个 int 的 160KB 数据）在扩容搬移后被 munmap 归还内核，新块落在新位置。

core 里 `print it._M_current` 取出的旧地址与自述的"扩容前 data"完全一致（同一基址 +0x28，it 在第 10 格）——**旧迭代器、旧存储、崩点三者用地址链闭合**。

生产上没有自述打印时，这条链要靠 bt 的业务行 + `it._M_current` 的值落在哪个区间来重建（项目 5 的 mappings 归属核查）。

### 为什么两案都要撑到 160KB

erase 案若只有 64 个元素（256 字节），掏空后 shrink（即 `v.shrink_to_fit()`，vector 收缩容量、把多余存储归还内核的成员函数）归还的块走 tcache（glibc 的线程级空闲块缓存，free 后页仍映射、块留在进程手里）——解引用静默读到垃圾（项目 9 的时崩时不崩）。

撑过 128KB 阈值后存储走 mmap，shrink 释放即 munmap——**确定性引爆**。这是本系列反复使用的规模武器：把"未定义行为的随机性"压缩成"页表事实的确定性"。

## Pitfalls & Q&A

- **现象：`print it` 报 cannot access，断案卡住**。pretty-printer 自动解引用失效迭代器。解法：`print it._M_current` 直读裸指针；容器本体用 `v._M_impl._M_start`；两者对比即失效实锤。
- **现象：遍历中 erase 崩在"下一次 ++it"而不是 `*it`**。erase 后 it 已失效，`++it` 对失效迭代器自增同样是未定义行为。解法：统一用返回值姿势 `it = v.erase(it);`（erase 返回"被删元素的下一个"的有效迭代器），循环不手写 `++it`。
- **现象：push_back 后旧迭代器"有时还能读到正确值"**。扩容搬移后旧块若走 tcache（小容量）页仍映射，读旧地址拿到的是旧数据的残影——比崩溃更危险的数据污染。解法：项目 9/11 的规模武器 + 本案的 mmap 化，让测试环境也必崩。

**Q1：为什么 vector 的迭代器失效规则比 list 严？** vector 的存储是连续数组——erase 要整体左移、扩容要整体搬家，结构决定了"牵一发动全身"。

list 是节点链表，删一个节点只废一个迭代器。选容器时"迭代器稳定性"是 list/map 的真实卖点之一。

**Q2：capacity 131072 这个数字哪来的？** 扩容循环把元素推到 80000 个。

capacity 按 2 的幂倍增停在 131072 个 int（512KB）。`info locals` 里 v 的 capacity 与 size 的差值就是"还没用满的预定量"——也是"reserve 一次到位"能省掉反复搬移的原理。

**Q3：erase 案里 `erase 后 *it = 11` 为什么不是 10？** it 指向第 10 格；erase 掉 begin（第 0 格）后全体左移一格，第 10 格现在是原来的第 11 个元素（值 11）。

it 本身没动，它指向的"格子编号"没变，变的是格子里住的人——这就是"左移错位"的精确含义。

**Q4：能不能让迭代器"永不失效"？** 没有免费午餐：`list`/`set` 稳定但失去随机访问；`std::span`/指针+长度视图可绕开所有权但生命周期要自己管。

工程上的正解是规则内化：凡持有迭代器/引用的代码，必须回答"容器在我持有期间被谁改过"。
