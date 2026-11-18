# 21 · 无符号 core 断案：符号分离与三路破译

> 生产二进制不带符号（strip 掉以减小体积并隐藏内部逻辑），崩出来的 core 里 bt 全是 `0x… in ?? ()`——但这不是死局。本实验走完符号分离→ strip → 崩溃 → 三路破译的完整链路：addr2line 直译 PC（program counter，程序计数器——CPU 当前执行指令的地址）回源码行、gdb 挂回分离符号文件恢复函数名、build-id 让 gdb 自动关联。断案能力从"有没有符号"升级为"知不知道去哪找符号"。

## Background

前面 20 个实验的 core 都出自带 `-g` 的二进制，bt 里函数名与行号一应俱全。但生产二进制为了减小体积和保护知识产权，几乎都经过 strip（剥离符号与调试信息）——崩出来的 bt 全是裸地址。

没有符号分离意识时，无符号 core 的处置只有两条路：猜（用地址偏移估算）或重编（加 -g 重跑期望复现）——前者不可靠，后者在偶发崩溃下不现实。

gcc 的符号分离机制解决了这个问题：构建期用 `objcopy --only-keep-debug` 把调试信息抽出来存成独立文件，`strip` 把裸二进制送进生产，core 崩了之后再拿符号文件做断案。关键在于知道"符号在哪、怎么挂回去"——本实验的三路破译就是这个。

## What

符号分离三部曲是构建期的一条流水线：

| 步骤 | 命令 | 产出 |
|:---|:---|:---|
| 1. 抽取 | `objcopy --only-keep-debug bin bin.debug` | bin.debug 含全部 DWARF（调试信息格式，记录"每个地址对应哪个函数/哪行"） |
| 2. 剥离 | `strip --strip-debug --strip-unneeded bin` | 裸二进制：无符号表（记录函数/变量名与地址对照的表）、无 DWARF |
| 3. 关联 | `objcopy --add-gnu-debuglink=bin.debug bin` | bin 尾部嵌入 .debug 文件名与 CRC |

可以把符号分离想成"把地图从行李里抽出来"：行李（二进制）轻装上路，地图（.debug）留在总部——出了事，凭行李上的编号（build-id）调地图出来对。但和地图不同的是，`addr2line` 这个工具能直接用 .debug 把 PC 地址翻译成源码行，不需要打开整个地图。

三路破译并行对照：

![无符号 core 三路破译：addr2line 直译 PC、gdb 挂回符号、build-id 自动关联](images/no_symbols.svg)

上图怎么读：主路径是符号分离→裸崩→addr2line 直译→符号恢复；分支边演示 add-gnu-debuglink 让 gdb 自动关联分离符号。cyan 卡片是构建期的三部曲命令，rose 卡片是三路破译的对照。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/21_no_symbols/images/no_symbols.html)
> （或本地打开 [`images/no_symbols.html`](images/no_symbols.html)）。

## When to Use

三件事发生时，符号分离与破译直接用：

- 生产二进制崩了、bt 全是 `?? ()`——用符号服务器上的 .debug 文件破译
- 安全审计要求二进制不暴露内部函数名——分离后照常部署
- 团队约定"调试信息只在符号服务器，不进生产机器"——本案就是标准的构建流水线

什么时候不需要：内部工具/开发版二进制（不 strip，直接 gdb）。

| 取证方式 | 需要 | 产出 |
|:---|:---|:---|
| addr2line | .debug 文件 + PC 地址 | 源码文件名:行号 + 函数名 |
| gdb + add-symbol-file | 同上 + 运行时基址 | 完整带符号 bt |
| build-id 自动关联 | .debug 放 /usr/lib/debug/.build-id/ | gdb 自动发现符号 |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器。

**第一步：符号分离 → strip → 真实崩溃**（`./run.sh crash`）：

```text
=====> [crash] strip 后的二进制崩出 core：bt 全是地址
  ...（gcc 一条 atoi 隐式声明 warning 与 bash 的 Segmentation fault (core dumped) 播报，略）...
  ⚠️  确认：build/crashsym 已是 stripped 且无 debuglink
  ✅ strip 版：exit 139，core 落盘
  ---- 崩溃前自述（stdout 可用，符号不可用） ----
  │ n=7 secret=52 buf=ok
  │ 踩雷前
```

**第二步：三路破译**（`./run.sh analyze`）：

```text
=====> [naked] 裸 core 的 bt：全部地址帧，无函数名
  │ #0  0x0000000000400950 in ?? ()
  ✅ 裸 bt：#0 = ?? () —— 符号已剥离，函数名全没了

=====> [addr2line] 破译一路：addr2line 直译 PC 地址 → 源码行
  │ main
  │ /work/crashsym.c:17
  ✅ addr2line（用分离的 .debug 符号文件）把 PC 翻译回 crashsym.c 源码行

=====> [buildid] 破译三路：objcopy --add-gnu-debuglink 后 gdb 自动发现分离符号
  │ #0  0x0000000000400950 in main (argc=2, argv=…) at crashsym.c:17
  ✅ add-gnu-debuglink 后：gdb 自动关联分离符号文件，bt 带源码行（生产部署的标准做法）
  ...（另有 [addsym]（破译二路）与 [verdict]（部署纪律）两个小节，此处略——完整见 logs/）...
```

诚实预期：-no-pie 编译使地址在编译期固定，addr2line 可直译——PIE（position independent executable，位置无关可执行文件）二进制需先减 ASLR（address space layout randomization，地址空间布局随机化）基址再译。

addr2line 的输出有两行：第一行是函数名（main），第二行是文件名:行号（/work/crashsym.c:17）。buildid 步骤在 add-gnu-debuglink 后 gdb 自动关联，bt 从 `?? ()` 变成带完整源码行——这是生产部署的标准做法。

## How It Works

### 手动断案：从裸地址到源码行的完整翻译

对 strip 版的 core 手动走一遍（transcript 逐字来自真实会话；-no-pie 下 #0 地址编译期固定）。

先重跑 `./run.sh crash`——它会重新编译、去掉 debuglink，否则上一步 buildid 已挂上符号，bt 直接带源码行。然后执行 `gdb -q build/crashsym cores/strip/core`：

**裸 bt——只有地址没有名字**：

```text
(gdb) bt
#0  0x0000000000400950 in ?? ()
#1  0x0000ffffaff384c4 in __libc_start_call_main (…) at …/libc_start_call_main.h:58
(gdb)
```

#0 是 `?? ()`：strip 剥掉了符号表，gdb 不知道 0x400950 是什么函数。但 #1 的 libc 帧还带名字——libc 是动态链接的，它的符号不在 strip 范围内。这提示了排查方向：**#0 在我们自己的二进制里**（地址 0x400950 在 -no-pie 下编译期固定），而 libc 帧证明程序是从 main 正常进入的。

**addr2line 直译 PC**——在 gdb 外面用 binutils（GNU 的二进制工具集，objcopy/strip/addr2line/readelf 都属于它）：

```text
$ addr2line -e build/crashsym.debug -f -C 0x0000000000400950
main
/work/crashsym.c:17
```

两行输出：函数名 `main`、文件:行号 `crashsym.c:17`。-f 给函数名，-C 做 C++ 名字反修饰（demangle，把编译器修饰后的符号名还原为可读形式）。.debug 文件里的 DWARF 数据就是"地址 → 源码位置"的映射表——addr2line 只是查表工具。

**gdb 挂回符号**——bt 恢复函数名：

```text
(gdb) add-symbol-file build/crashsym.debug 0x0000000000400740
(gdb) bt
#0  main (argc=2, argv=…) at crashsym.c:17
17	        *p = n;                             /* ← 崩溃点：NULL 解引用 */
(gdb)
```

`add-symbol-file` 的第二个参数是 `.text` 段（代码段）的加载地址——用 `readelf -S build/crashsym.debug | grep .text` 查 Section 地址列；注意不是 0x400000 那个 LOAD 段基址。

挂上后 bt 从 `?? ()` 变成 `main () at crashsym.c:17`——**符号恢复不是重建符号，是把"地址 → 名字"的映射表重新挂载**。

### add-gnu-debuglink：让 gdb 自动找符号

`objcopy --add-gnu-debuglink=bin.debug bin` 在 bin 尾部嵌入一个特殊 section（.gnu_debuglink），记录 .debug 文件的文件名与 CRC（循环冗余校验，一种内容校验值）。

gdb 打开 core 时看到这个标记，自动在二进制所在目录（或 /usr/lib/debug/.build-id/<id>/）找 .debug 文件并加载——**手动 add-symbol-file 变成全自动**。

生产部署的标准做法：构建流水线输出裸二进制（进生产）与 .debug 文件（进符号服务器/制品库），崩溃后用 build-id 关联。

本案 -no-pie 简化了基址对齐的复杂度；PIE 二进制的 add-symbol-file 需要额外提供运行时基址（从 core 的 mappings 或 NT_FILE 读取），原理相同。

## Pitfalls & Q&A

- **现象：`strip --strip-debug` 后 bt 仍有函数名（如 `main ()`）**。`--strip-debug` 只删 DWARF，符号表 `.symtab` 还在，gdb 仍能查到函数名。
  解法：`strip --strip-debug --strip-unneeded` 把调试信息与符号表一起删（gdb 手册推荐的标准写法，run.sh 用的就是它）；实测 `--strip-debug --strip-unneeded` 后 bt 才变成 `?? ()`。
- **现象：addr2line 对 PIE 二进制直译不出正确行号**。PIE 的地址是运行时基址 + 静态偏移，.debug 里的 DWARF 只记录静态偏移。解法：从 core 的 mappings 读出加载基址，PC 减基址后再 addr2line；或直接在 gdb 里 `add-symbol-file` 指定基址。
- **现象：`add-symbol-file` 报 "read the section info from the symbol file"**。第二个参数（.text 基址）不对或缺失。解法：`info proc mappings` 从 core 里读出二进制的加载基址，传给 add-symbol-file；build-id 方法则自动处理。

**Q1：符号分离后，strip 过的二进制还能正常运行吗？** 能。strip 删的是"调试用的元数据"（符号表 + DWARF），不影响代码段、数据段与运行时逻辑——

strip 是生产部署的标准操作，不是破坏。

**Q2：build-id 是什么？** `readelf -n` 输出的 GNU Build ID 是链接器按内容哈希生成的唯一标识。gdb 按 /usr/lib/debug/.build-id/<前两位>/<剩余>.debug 的约定查找——

两个二进制内容不同则 build-id 不同，不会错配。这就是符号服务器的组织方式。

**Q3：addr2line 与 gdb `info line` 有什么区别？** addr2line 是独立工具，不需要启动 gdb 会话——CI 管道里批量翻译 PC 很方便。

gdb 的 `info line` 在会话内即时查询，可配合 `list` 直接看源码。两者查同一张 DWARF 表，结果一致。

**Q4：PIE 与 -no-pie 的选择影响断案复杂度吗？** PIE（默认开启）提供 ASLR 保护但让 addr2line 需先减基址；-no-pie 地址固定但牺牲安全性。

生产二进制通常 PIE——破译时从 core 的 NT_FILE/mappings 读基址、PC 减基址后 addr2line，多一步但完全可控。
