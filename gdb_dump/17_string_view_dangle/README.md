# 17 · string_view 悬垂：引用语义的视图，指向已释放的堆

> string_view（C++17 的非拥有字符串视图）只存 (ptr,len) 二元组、不持有内存——引用语义意味着它不延长任何人的生命周期。本实验让视图指向注定消亡的堆块：case A 绑定函数按值返回的临时 string（声明语句一结束临时即析构）、case B 绑定 vector\<string\> 元素（erase 析构元素）；两者都是 ≥256KB 的大 string，走 glibc 的 mmap 分配、free 即 munmap，使用视图必崩出确定性 SIGSEGV（段错误——访问未映射内存的信号）与 core（core dump，进程崩溃时操作系统转储的内存现场文件）。对照组 case C 证明 push_back 扩容搬移不悬垂：只浅拷贝 string 对象、堆缓冲不动。取证链四步：bt 定位使用行 → p sv 读二元组 → info proc mappings 对账 → strings 找回运行期副本。

## Background

裸悬垂指针（项目 5）好认：指针变量一眼可疑。string_view 麻烦在它长得像值类型——赋值、传参、存容器全合法，编译器一声不吭，悬垂被藏进生命周期规则里。

与项目 9 的 UAF（use-after-free，释放后使用）同源，但触发方式不同：UAF 是手动 free 忘了置空，本案是"对象析构时视图还活着"——临时对象、容器元素这些自动析构点，替代了手动 delete 的位置。

项目 9 讲过小块 UAF 时崩时不崩：glibc 的 tcache（线程级空闲块缓存）让释放的页继续映射，旧数据被悄悄复用。本案用 ≥256KB 的大 string 把"时崩时不崩"变成"必崩"——确定性是断案的前提，两个 case 加一个对照，每个结论都留了验证方法（core 取证、反汇编、strace）。

## What

string_view 在 libstdc++ 里就是两个字段：`size_t _M_len` 与 `const char* _M_str`。按值拷贝只复制这 16 字节；构造它的 string 析构后，它就是指向已释放堆的视图。

哪些操作真的悬垂、哪些不悬垂：

| 视图指向 | 随后操作 | 堆缓冲的下场 | 崩吗 |
|:---|:---|:---|:---|
| 临时 string（case A） | 声明语句结束，临时析构 | free + munmap | 必崩 |
| vector\<string\> 元素（case B） | erase 析构元素 | free + munmap | 必崩 |
| vector\<string\> 元素（case C 对照） | push_back 扩容搬移 | 不动（只浅拷贝 string 对象） | 不崩 |

大小 string 的分界是 glibc malloc 的 mmap 阈值（默认 128KB）：更小的分配在主堆上，free 后页还映射着、内容不清零——那是项目 9 的 tcache 世界；更大的分配独占一段 mmap 映射，free 即 munmap，再访问就是缺页 SIGSEGV。

![string_view 悬垂：临时析构与元素析构让 (ptr,len) 指向 munmap 后的地址空洞；扩容搬移只浅拷贝不悬垂；bt→二元组→对账→strings 四步取证](images/string_view_dangle.svg)

上图怎么读：主路径是 (ptr,len) 二元组的命运——绑定 mmap 堆块 → 析构事件（临时出语句 / erase 元素）→ sv[0] 使用行 SIGSEGV。下方两条证据线分别是 mappings 对账（ptr 不在任何区间）与 strings 找回运行期副本，右下角是 case C 对照（扩容搬移、缓冲不动、不崩）。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/17_string_view_dangle/images/string_view_dangle.html)
> （或本地打开 [`images/string_view_dangle.html`](images/string_view_dangle.html)）。

## When to Use

三件事发生时，本案的取证链直接用：

- 崩溃退出码 139、bt #0 直接落在某行"读字符串"的代码上——那行用了 string_view / c_str() / data()
- review 里看到"函数返回 string_view""视图比容器活得久"——照生命周期规则表逐条对照
- UAF 疑案怀疑"引用语义类型"参与——用本案的 (ptr,len) 对账手法定性

什么时候不需要：string_view 只做函数参数（调用方保证实参活得过调用）与局部短命视图；要跨作用域持有字符串就拷一份 string——所有权类型是唯一安全的姿势。

| 崩溃形态 | bt 特征 | 本案对应 |
|:---|:---|:---|
| SIGSEGV + 使用行即 #0 | 引用返回的解引用落在调用方 | string_view 悬垂（本案） |
| SIGSEGV + 数据被翻新 | tcache 复用、内容换主 | 项目 9 |
| SIGSEGV + 地址很小 | NULL 系偏移 | 项目 4 |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器。

**第一步：三个 case 真实运行**（`./run.sh crash`）：

```text
=====> [crash] string_view 悬垂：temp/elem 真实 SIGSEGV，grow 对照不崩
  ✅ temp：exit 139，core 落盘
  ---- 程序自述（stdout 原文，崩溃前已落袋） ----
  │ A: 视图已绑定 (ptr=0xffffa38a6010, len=262192) —— 临时 string 已析构，马上读 sv[0]
  ✅ elem：exit 139，core 落盘
  ---- 程序自述（stdout 原文，崩溃前已落袋） ----
  │ B: 视图已绑定 (ptr=0xffff99316010, len=262192) —— erase 将析构元素
  │ B: erase 完成，vector 还剩 0 个元素，马上读 sv[0]
  ✅ grow：exit 0，扩容搬移后 sv 依然可读（对照实验不崩、不产 core）
  │ C: 扩容前 (ptr=0xffff8d3d6010, len=262192)
  │ C: 扩容搬移后 sv 依然可读：sv.data=0xffff8d3d6010 vs[0].data=0xffff8d3d6010（同址）first=|SVWEEP-GROW-5566|
  ...（temp/elem 各有一行 bash 的 Segmentation fault (core dumped) 播报，略）...
```

**第二步：断案四步**（`./run.sh analyze`）：

```text
=====> [analyze-temp] temp：bt 定位使用行 + 读出视图 (ptr,len) 二元组
  │ Program terminated with signal SIGSEGV, Segmentation fault.
  │ #0  0x0000aaaae60d1940 in CaseTempBind () at string_view_dangle.cpp:32
  │ 32	    char c = sv[0];              /* ← 使用行：读悬垂视图首字符 → SIGSEGV */
  ✅ 崩溃定位：string_view_dangle.cpp:32 —— 视图的使用行（operator[] 返回 const char&，解引用落在调用方，bt #0 即案发地）
  │ $1 = 262192
  │ $2 = <error: Cannot access memory at address 0xffffa38a6010>
  │ $3 = 0xffffa38a6010
  ✅ 视图二元组 (ptr=0xffffa38a6010, len=262192) —— 与程序自述一致；len ≥ 128KB → mmap 分配

=====> [reconcile-temp] temp：info proc mappings 对账 —— ptr 不在任何映射区间
  │ mappings 共 22 行区间；文本 grep "0xffffa38a6010" 命中 0 行；区间包含判断：无命中
  ✅ 对账通过：22 行区间无一包含 0xffffa38a6010（证据落盘 logs/dangling.txt）

=====> [bequest] strings 在 core 里找回运行期副本 —— 悬垂 ≠ 没指向过
  │    1190 SVWEEP-TEMP-7749 | fille
  │   17338 SVWEEP-TEMP-7749 | filler 0123456789 abcdefghij padding
  │ ...共 2396 处（完整清单见 logs/bequest_temp.txt）
  ✅ 两份 core 各找回 2396/2394 处运行期副本：数据真实存在过、随后被释放
```

诚实预期：ptr/pc/argv 等地址随 ASLR（地址空间随机化）每次运行不同，二元组的 len=262192 恒定（填充单元长度的整数倍）。bt 里 #0 出现两次属正常——gdb 加载 core 先打一次 #0 摘要、bt 再打一遍（项目 9 同现象）。`info locals` 里 `c = 0 '\000'`：崩溃发生在赋值完成前，c 还没被写入。

strings 首处命中是截断行（`…| fille`）——最早期的中间块只装下单元前半截；命中总数（2396/2394）多次运行稳定（分配时序确定）。与项目 15 不同，本案 core 里没有 .rodata 格式串副本：本镜像内核对这种体量二进制的只读页不全量落盘（实测 `strings -t x core | grep %04d` 零命中；完整标记编译期也不在二进制里——`strings build/string_view_dangle | grep 7749` 为空可证）。运行期堆副本是"内容曾存在"的唯一存在证明。

## How It Works

### 手动断案：读二元组与对账

对 temp 的 core 手动走一遍（transcript 逐字来自真实会话；地址随 ASLR 每次运行不同）。容器里执行 `gdb -q build/string_view_dangle cores/temp/core`：

```text
(gdb) bt 6
#0  0x0000aaaae60d1940 in CaseTempBind () at string_view_dangle.cpp:32
32	    char c = sv[0];              /* ← 使用行：读悬垂视图首字符 → SIGSEGV */
#0  0x0000aaaae60d1940 in CaseTempBind () at string_view_dangle.cpp:32
#1  0x0000aaaae60d1d40 in main (argc=2, argv=0xfffff724a598) at string_view_dangle.cpp:63
(gdb) p sv
$1 = <error: Cannot access memory at address 0xffffa38a6010>
(gdb) p/x (void*)sv._M_str
$2 = 0xffffa38a6010
(gdb) p/d sv._M_len
$3 = 262192
(gdb) x/2gx &sv
0xfffff724a3a8:	0x0000000000040030	0x0000ffffa38a6010
(gdb)
```

bt #0 直接就是使用行，中间没有 operator[] 帧：string_view::operator[] 返回 `const char&`（引用），真正的解引用指令 `ldrb w0, [x0]` 落在调用方——验证：`objdump -d --disassemble=_ZL12CaseTempBindv build/string_view_dangle`，可见 `bl <operator[]>` 在 0x193c、`ldrb` 紧随其后在 0x1940。

`p sv` 的报错本身就是悬垂证据：libstdc++ 的 pretty-printer 想读内容打印，一碰 _M_str 就 Cannot access memory。绕开它直接读成员：`p/x (void*)sv._M_str` 与 `p/d sv._M_len` 给出干净的 (ptr,len) 二元组。

`x/2gx &sv` 打出栈上二元组的原形：第一字 0x40030 就是 262192（len），第二字才是 ptr——libstdc++ 成员顺序先 _M_len 后 _M_str。这个 ptr 与崩溃前程序自述的 `ptr=0xffffa38a6010` 一致（同一运行），证明 core 里的视图就是案发那个。

**对账**：`info proc mappings` 列出崩溃瞬间的全部映射区间（logs/mappings_temp.txt，22 行）。脚本对每行做区间包含判断：0xffffa38a6010 不落在任何一行——munmap 已把页从地址空间摘除，剩下的是地址空洞（对账手法同项目 5，证据落盘 logs/dangling.txt）。

### 必崩的机制：mmap 分配、free 即 munmap

造串时 string 按 56 字节单元倍增扩容，strace 可见完整时序（验证：`strace -e trace=mmap,munmap ./build/string_view_dangle temp`）：

```text
mmap(NULL, 233472, ...)  = 0xffffad7f7000   ← 中间副本 ≥128KB，走 mmap
mmap(NULL, 462848, ...)  = 0xffffad786000   ← 最终缓冲（sv 指向它，用户指针 +0x10）
munmap(0xffffad7f7000, 233472)              ← 中间副本被更大缓冲替换
munmap(0xffffad786000, 462848)              ← 临时 string 析构，sv 悬垂，之后无任何 mmap
```

glibc malloc 默认 128KB 以上走 mmap 独立映射：free 它不是挂进空闲链表而是立即 munmap——页从地址空间摘除，再访问必缺页 SIGSEGV。这正是断案要的确定性：换成 4KB 小 string 就落回项目 9 的世界（free 进 tcache、页还映射着、时崩时不崩）。

反汇编还能给出"临时何时死"的二进制级证据：0x18fc 把 string 转成 string_view，0x1908 就调析构（`bl D1Ev`），printf 与崩溃都在其后——临时确实死在声明语句末尾。

### strings 找回的副本是谁留下的

视图指向的 462848 字节缓冲已被 munmap，core 里没有它；命中的 2396 处标记副本来自造串倍增过程中留下的 <128KB 中间块——free 不清零、主堆页在崩溃时仍映射、core 整页拓印（呼应项目 9 的"释放不清零"）。

这组副本恰好证明"悬垂 ≠ 没指向过"：数据真实存在过，随后被释放。取证分工——mappings 回答"现在还能不能访问"，strings 回答"曾经有没有内容"。

### 对照 case C 为什么安全

push_back 扩容搬移的是 vector 的内部数组：新数组里放的是 string 对象的浅拷贝（move——32 字节的 ptr+size+cap 三元组），堆缓冲一动不动。所以 sv 与扩容后的 vs[0].data() 同址（程序自述可证），继续读完全合法。

真正释放缓冲的是元素析构（erase/clear/pop_back/整体析构）——"哪种容器操作真的会悬垂"的答案就在这里：盯住"谁析构了持有缓冲的 string 对象"，而不是"谁动了容器结构"。

## Pitfalls & Q&A

- **现象：把 kBig 改成 4096 后"有时不崩"**。小分配在主堆，free 只进 tcache；读旧数据可能读到原值、可能被复用翻新。解法：这正是项目 9 的时序世界，"必崩"需要 mmap 分配（≥128KB）作前提。
- **现象：`p sv` 报 error 而不是打印字符串**。pretty-printer 读悬垂内存失败。解法：改读成员 `p/x (void*)sv._M_str`、`p/d sv._M_len`——报错本身也是悬垂的当场证据。
- **现象：erase 后 vs.size()==0 但 sv 还"看着合理"**。视图指向的是元素的堆缓冲而非数组槽位；erase 后缓冲已 munmap，"看着合理"只是地址还印在纸上。解法：mappings 对账一锤定音。

**Q1：`const string&` 也这么容易悬垂吗？** 不会在同样的代码里悬垂：`const string& r = MakeBigString();` 触发生命周期延长规则，临时活到引用死；string_view 不是引用类型，享受不到延长，绑定表达式的临时在语句末尾就死。真正的同族陷阱是函数返回 string_view / c_str()：指向局部 string 的视图随局部变量析构悬垂。

**Q2：为什么完整标记不在二进制 .rodata 里？** 标记由 `snprintf("%s-%04d", …)` 运行期拼出，.rodata 只有格式串（`strings build/string_view_dangle | grep 7749` 为空可证）。这让 core 里的每一处 `SVWEEP-TEMP-7749` 命中都必然是运行期堆副本——项目 15 的"动态消息"同手法。

**Q3：怎么防这类悬垂？** 三条边界：string_view 只做参数与局部短命视图；不返回指向局部 string 的视图（返回 string 或调用方传入的缓冲）；持有视图期间禁止对来源容器做元素析构类操作。底线：需要所有权就拷 string，视图只省拷贝不省心智。

**Q4：本案 core 与项目 9 的 core 断案手法差在哪？** 项目 9 用 x/16gx 看内容翻新（块还映射着、能读）；本案块已 munmap，x 读不了，改用 (ptr,len) 二元组 + mappings 对账定性。两案都靠 strings 找内容残迹——"页还在"读内容、"页没了"对账地址空洞。
