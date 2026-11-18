# 10 · double free：glibc 当场拦下重复释放

> 同一块内存 free 两次，glibc 不再沉默：tcache key 检测命中，`free(): double free detected in tcache 2` 打上 stderr，进程 SIGABRT（exit 134）并留下 core（核心转储文件：进程被致命信号终止时，内核把当时的寄存器与内存现场写成的一个文件，gdb 读它即可还原案发时刻）。本实验真实触发这一切，从 core 里读出**完整的 abort 调用链**——惊喜发现：错误消息文本本身就定格在 bt #5 的参数栏里，"core 里能不能复活错误消息"的答案比想象中更有趣。

## Background

double free 是 UAF 的孪生兄弟：前者重复归还，后者使用已归还的。

历史上它比 UAF 更危险——两次 free 会让同一个块挂两次空闲链表，后续分配出两个指向同一内存的"合法"指针，堆被彻底搅乱，很多著名的漏洞利用正是从它起步。

老版本 glibc 对此几乎不设防：第二次 free 静默成功，灾难延迟到深处的某个 malloc 才爆。

glibc 2.29 引入 tcache key 检测，第二次 free 当场被抓；2.34 起又把 key 改为线程级随机值，堵住"照抄 key 绕过检测"的路。局面从静默变成确定性拦截——进程 abort，现场完整定格。

本实验就是一场"当场被抓"的完整解剖：谁检出的（tcache key）、怎么报的（malloc_printerr 消息链）、core 里能取证到什么（bt 全链 + 消息文本）。

## What

double free（双重释放）是对同一指针调用两次 free。glibc 的防线是 tcache key。tcache（thread cache，glibc 的线程本地空闲块缓存——每个线程一份，按块尺寸分链存放刚释放的小块）给每个空闲块带一把 key。

free 时在块内偏移 8 处写入标识，再次 free 同一块时这个标识原样还在——glibc 遍历 tcache 链表二次确认后，判定 double free，走消息链终止进程。

可以把 tcache key 想成酒店退房时在门锁里嵌入一次性封条：重复退房时前台看到封条还在，立刻知道"这间房昨天已经退过了"。但和封条不同的是，key 还兼作 UAF 检测的原料（项目 9 里 B 时序第 9~16 字节的"随机值"就是它），一个机制两用。

从第二次 free 到 core 落盘的完整生成链：

![double free 生成链：free1 入库 → free2 key 命中 → malloc_printerr → abort → SIGABRT core](images/double_free.svg)

上图怎么读：主路径是生成链的四步——第一次 free 入库（写入 key）→ 第二次 free key 命中（遍历确认）→ malloc_printerr（消息串作参数入栈）→ abort 转 SIGABRT。图中"消息可复活"卡片回答本实验最有趣的问答：错误消息文本就定格在 core 的 bt 参数栏里。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/10_double_free/images/double_free.html)
> （或本地打开 [`images/double_free.html`](images/double_free.html)）。

## When to Use

三件事发生时，本实验的解剖法直接用：

- stderr 出现 `free(): double free detected in tcache 2` 之类的堆消息 + core——用 bt（backtrace，gdb 的回溯命令，从崩溃点逐帧打印"谁调用了谁"的调用链）回溯到业务行
- 堆相关崩溃但 bt 深入 glibc 内部（_int_free / malloc_printerr）——学会"穿过 glibc 帧回业务层"
- 评估代码里的所有权语义（ownership：约定一块内存由谁负责释放的归属规则）——本案就是"没有归属的裸指针被两次交还"的反面教材

什么时候不需要：开发期已部署 valgrind（内存错误检测器，程序跑在它的沙箱里，每次 malloc/free 都被逐笔核对）或 ASan（AddressSanitizer，编译器内置的同类检测器）时。

这些工具当场即有完整分配/释放栈，无需 core。

| 证据 | 内容 | 对应验收 |
|:---|:---|:---|
| stderr 横幅 | free(): double free detected in tcache 2 | 消息与现场同源 |
| bt #8 | main () at df_test.c:11（第二次 free 行） | 业务行定位 |
| bt #5 参数栏 | malloc_printerr 的消息串原文 | 消息可从 core 复活 |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器。

**第一步：真实触发 double free**（`./run.sh crash`）：

```text
=====> [crash] 同一指针 free 两次：glibc 检测 → abort → SIGABRT 真实生成 core
  ✅ df：exit 134，core 落盘
  ✅ stderr 横幅：free(): double free detected in tcache 2
  ---- 程序自述与 glibc 消息（stderr 原文） ----
  │ p = 0xaaaadea222a0（64 字节）
  │ 第一次 free：正常入库 tcache
  │ 第二次 free：同一块再交一次 —— tcache key 检测即将触发
  │ free(): double free detected in tcache 2
```

诚实预期：编译时 gcc 会打印 use-after-free 警告（-Wall/-Wextra 对本实验代码的常规提示——这个"警告"正是我们要的现场）；程序三句自述之后紧跟 glibc 的消息行（无缓冲 stdout，顺序与代码一致）；exit 134 = 128 + SIGABRT(6)。

bash 另打印一行 `Aborted (core dumped)` 播报。

glibc 的版本行为是断言的前提——本镜像锁定 glibc 2.39，其他版本的消息措辞与检测点可能不同。

**第二步：core 断案——abort 全链与业务行**（`./run.sh analyze`）：

```text
=====> [analyze] core 断案：abort 调用链回溯到第二次 free 的业务行
#0  __pthread_kill_implementation (threadid=..., signo=signo@entry=6, ...) at ./nptl/pthread_kill.c:44
  ...（#1 pthread_kill_internal / #2 raise / #3 abort / #4 __libc_message_impl，此处节选）...
#5  0x0000ffffb67c1fdc in malloc_printerr (str=str@entry=0xffffb68900f8 "free(): double free detected in tcache 2") at ./malloc/malloc.c:5775
#6  0x0000ffffb67c44fc in _int_free (...) at ./malloc/malloc.c:4541
#7  0x0000ffffb67c6e68 in __GI___libc_free (mem=<optimized out>) at ./malloc/malloc.c:3398
#8  0x0000aaaade850940 in main () at df_test.c:11
  ✅ 案发链闭合：df_test.c:11（第二次 free）→ malloc_printerr → abort → SIGABRT
```

**第三步：valgrind 交叉印证**（同一条 `./run.sh analyze` 内，输出为节选）：

```text
=====> [valgrind] 交叉印证：valgrind 在第二次 free 当场报 Invalid free
  │ ==47== Invalid free() / delete / delete[] / realloc()
  ✅ valgrind 印证：double free 被当场指认（含第一次 free 的分配栈）
```

诚实预期：crash 块自述里 p 的堆地址、bt #0 的 threadid 数值、帧地址每次运行不同；#5 参数栏的消息串与 crash 步 stderr 横幅逐字一致（同源）。

glibc 内部帧带 `warning: ... No such file or directory`（gdb 找不到 glibc 源码，无害）。valgrind 输出的进程号（==47==）随机。bt 为节选（#1/#2 等信号链中段帧略）。

## How It Works

### 手动断案全流程：穿过 abort 链找业务行

对 df 的 core 手动走一遍（transcript 逐字来自真实会话；地址每次运行不同）。宿主机执行 `docker run --rm -it -v "$PWD":/work -w /work gdb-lab:ubuntu24 bash` 进入容器（退出用 exit）。

也可一行直达：`docker run --rm -v "$PWD":/work -w /work gdb-lab:ubuntu24 bash -c 'gdb -q build/df_test cores/df/core'`。进入后执行 `gdb -q build/df_test cores/df/core`：

**bt 9 全链通读**——SIGABRT 的 bt 比 SIGSEGV 长（内核到 glibc 再到业务层），但每一帧都有名字：

```text
  ...（#0 pthread_kill / #1 pthread_kill_internal / #2 raise 信号链帧略，完整链见 Quick Start 第二步）...
#3  0x0000ffffb6757e00 in __GI_abort () at ./stdlib/abort.c:79
#4  0x0000ffffb67aaac4 in __libc_message_impl (
    fmt=fmt@entry=0xffffb6894c68 "%s\n") at ../sysdeps/posix/libc_fatal.c:134
#5  0x0000ffffb67c1fdc in malloc_printerr (
    str=str@entry=0xffffb68900f8 "free(): double free detected in tcache 2") at ./malloc/malloc.c:5775
#6  0x0000ffffb67c44fc in _int_free (av=..., p=p@entry=..., have_lock=...) at ./malloc/malloc.c:4541
#7  0x0000ffffb67c6e68 in __GI___libc_free (mem=<optimized out>) at ./malloc/malloc.c:3398
#8  0x0000aaaade850940 in main () at df_test.c:11
(gdb)
```

读法自底向上：#8 是业务肇事行（df_test.c:11，第二次 free）；#7~#5 是 glibc 的检测链（_int_free 检查 → malloc_printerr 报告）；#4~#0 是终止链（libc_message 打印 → abort → raise → pthread_kill）。

**SIGABRT 的 bt 天然自带"报错理由"**——#5 的参数栏原样写着完整消息文本。

**`frame 8` + `info locals` 落到业务层**：

```text
(gdb) frame 8
#8  0x0000aaaade850940 in main () at df_test.c:11
11	    free(p);                            /* ← glibc 检测到 double free → abort */
(gdb) info locals
p = 0xaaab0d39c2a0 "\234\323\260\252\n"
(gdb)
```

main 是 `int main(void)`，没有函数参数——所以用 `info locals` 而不是 `info args`。

p 的值与 crash 步自述的第一个打印同类（堆地址每次运行不同）；尾部引号内容是 gdb 把 char* 按字符串渲染出的堆内残留字节，无害。修复方向明确：所有权唯一化（第二次 free 前置 NULL，或改用所有者对象管理释放）。

**消息复活的实证**——在 #5 帧里把参数串打印出来：

```text
(gdb) frame 5
#5  0x0000ffffb67c1fdc in malloc_printerr (
    str=str@entry=0xffffb68900f8 "free(): double free detected in tcache 2") at ./malloc/malloc.c:5775
(gdb) x/s str@entry
0xffffb68900f8:	"free(): double free detected in tcache 2"
(gdb)
```

`x/s str@entry`（@entry 表示取进入 malloc_printerr 那一刻的参数值）直接从 core 的只读段把消息文本读出来——stderr 的输出行为过去了，但消息串本身住在 .rodata，core 里的指针还指着它。

**"core 里能复活错误消息吗"的完整答案：能读到文本（本案实证），读不到输出动作**。这一手在生产上很有用：core 转来时 stderr 早被日志系统吞掉，bt 参数栏就是最后的消息来源。

### tcache key 的检测逻辑

glibc 2.29+ 的 free 路径：块入 tcache 前检查块内偏移 8 的字段——若等于本线程 tcache 的 key，说明它已经在空闲链表里，遍历链表逐块确认；确认命中则 malloc_printerr 报告并终止。

消息尾部的 "2" 是 tcache 的内部编号（每尺寸一条链）。key 自 2.34 起由线程级随机值担当，误报率可忽略；代价是每个 free 块 8 字节的记账位。

### 与 valgrind 的分工（同案两证）

valgrind 在第二次 free 当场报 `Invalid free()` 并附第一次 free 的分配栈——它证明"错在何时何行"；core 的 abort 链证明"进程如何终止、消息是什么"。

生产上两者互补：valgrind/ASan 用于开发期拦截（本案三秒内即可复现指认），core 分析用于已发布服务的现场（valgrind 不可能常驻线上）。

## Pitfalls & Q&A

- **现象：exit 133/135 而不是 134**。128+N 的 N 不是 SIGABRT——SIGTRAP(5)/SIGBUS(7) 意味着崩在别处（如项目 9 的未对齐签名跳转）。解法：先 `info program` 看信号，别把所有非零退出都当 abort。
- **现象：bt 里 abort 链之后还有几十层帧（信号处理相关）**。SIGABRT 的 core 偶尔把信号投递路径也展开。解法：认准 `__GI_abort → malloc_printerr → _int_free → 业务层` 主链，信号层帧跳过即可。
- **现象：堆消息是 `free(): invalid pointer` 或 `malloc(): corrupted top size`**。同为 malloc_printerr 报告、同一条 abort 链，只是检测点不同（野指针 free / 堆元数据被踩——后者是项目 11 的主题）。解法：读消息前缀判断检测点，断案手法与本实验一致。

**Q1：为什么 glibc 宁可 abort 也不"温柔地"忽略第二次 free？** 因为忽略更危险：同一块挂两次空闲链，后续两次分配会给出重叠指针，写穿只是时间问题。确定性早崩（fail fast）把灾难压缩到肇事现场，这是堆健壮性设计的基本取向。

**Q2：`__libc_message_impl` 的 fmt 是 "%s\n"，真正的消息在哪？** 在可变参数里——即 #5 传下来的 str 指针。glibc 的消息链是"格式串 + 参数指针"两级传递，core 里两级都能读到（fmt 在 #4 参数栏，str 在 #5 参数栏）。

**Q3：key 机制能被绕过吗？** 攻防视角可以（攻击者改写 key 使检测失效），工程视角不必对抗——绕过 key 需要写内存的能力，那本身就是另一类更严重的 bug。防御纵深：key 拦常见事故，堆完整性校验（项目 11）拦深水区。

**Q4：同一指针 free 两次都拦，那两个不同指针指向同一块（别名）各 free 一次呢？** 同样命中：第二次 free 时块内 key 仍在（两次 free 操作的是同一块内存）。别名 double free 是真实生产事故的常见形态——根因在所有权设计，key 只负责拉警报。
