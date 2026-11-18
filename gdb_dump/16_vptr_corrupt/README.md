# 16 · vptr 被破坏：读表崩与跳转崩的两种 #0 形态

> 多态对象靠对象头的 vptr（虚表指针，指向 vtable——编译器为每个多态类生成的函数指针表）找到虚函数实现；vptr 一旦被写坏，虚调用就会偏离正轨。本实验两案并排：smash 案把 vptr 指向伪造的假表（读表成功，表项是签名（程序预先写入、用于事后认领的标记值 0x5a5a…58） → 跳进垃圾 → **无名帧**），dtor 案析构后再调用（vptr 槽位被 tcache（glibc 的线程级空闲块缓存，free 后块的前 16 字节被其记账元数据覆盖）元数据顶替为堆外垃圾 → **读表阶段就崩，pc 停在 main 的命名帧**）。两种 #0 形态都能定性——这是本项目最核心的发现。

## Background

多态调用 `w->salary()` 的机器真相是三步：读对象头的 vptr → 用虚函数在表中的槽位偏移取出函数指针 → 跳转。三步中任何一环踩到坏数据，崩法就不同——但"无名帧"的 bt（#0 显示 `0x… in ?? ()`）常让断案者直接放弃。

没有"两种崩法"意识时，看到无名帧就认定"栈坏了/二进制错了"；看到命名帧 #0 = main 又会误以为 main 自己有 bug。实际上两种形态分别对应破坏发生的**位置**：坏在"表内容"（跳转崩，无名帧）与坏在"表指针本身"（读表崩，命名帧）。

本实验两案各造一种：smash 案伪造可读的假 vtable 让 pc 真正跳进垃圾；dtor 案析构后利用 tcache 元数据顶替 vptr 让查表即崩。两种 core 的取证姿势与修复方向一并给出。

## What

vptr 是多态对象头部隐藏的指针，编译器在构造时写入 vtable 地址；虚调用按"对象头 → vtable 槽位 → 函数指针"三级寻址。破坏 vptr 的两个位置决定两种 #0 形态：

| 破坏位置 | 调用时行为 | bt #0 形态 | 本实验案例 |
|:---|:---|:---|:---|
| vptr 指向**可读**的假表 | 读表成功，表项是垃圾函数指针 → 跳进垃圾 | 无名帧 `0x… in ?? ()` | smash 案（伪造假表） |
| vptr 槽位本身是**不可读**垃圾 | 第一步读 vptr → 或读表时缺页 | 命名帧 `main () at 案发行` | dtor 案（tcache next 顶替） |

可以把 vtable 想成一本"部门通讯录"：vptr 是"通讯录放在哪"的指针，虚调用是"翻到某页拨号"。

通讯录被换成一本可读的假册子（smash）——照着拨出去就是空号（跳进垃圾，无名帧）；"放在哪"那页字被涂了（dtor）——翻册子的动作本身失败，人还站在原地（命名帧）。但和通讯录不同的是，两种事故都能从拨号现场回指到"谁换了册子"。

两案的崩法对照：

![vptr 被破坏：smash 案跳进签名无名帧、dtor 案读表崩命名帧，两种 #0 都能定性](images/vptr_corrupt.svg)

上图怎么读：上两条泳道各走一种破坏路径——smash 案伪造可读假表后虚调用跳进签名（无名帧），dtor 案析构后 vptr 槽位被 tcache next 顶替（堆外垃圾，读表即崩，命名帧）。两条证据流汇入"两种 #0 都能定性"。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/16_vptr_corrupt/images/vptr_corrupt.html)
> （或本地打开 [`images/vptr_corrupt.html`](images/vptr_corrupt.html)）。

## When to Use

三件事发生时，两种崩法的判别直接用：

- bt #0 是 `?? ()` 无名帧且 pc 是"眼熟"的值（签名/指针形态）——跳转崩，回指写入者
- bt #0 停在 main 里的一条 `ldr` 上——读表崩，被读的地址（寄存器/反汇编）指认 vptr 槽位的坏值
- review 多态对象的内存操作——memset/裸指针写是 vptr 破坏的头号来源

什么时候不需要：没有虚函数的对象没有 vptr（破坏它只是普通堆溢出）；已用智能指针管理多态对象生命周期的代码。

| 崩溃形态 | 定性 | 下一步 |
|:---|:---|:---|
| 无名帧 + pc 是签名值 | 跳转崩（假表） | 回指写入签名的写操作 |
| 命名帧 + 崩在 ldr（读表） | vptr 槽位坏 | 回指顶替槽位的操作（free/越界） |
| 无名帧 + pc 是堆元数据 | use-after-free（释放后使用，UAF）家族 | 项目 9 的时序分析法 |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器。

**第一步：两案各自真实崩溃**（`./run.sh crash`）：

```text
=====> [crash] 两案各自真实崩溃：伪造可读签名假表(139) / 析构后调用(139)
  ✅ smash：exit 139，core 落盘
  │ A: w->salary()=9000（正常调用）
  │ B: vptr 已指向伪造 vtable（表项全是 0x5a5a…58）
  ✅ dtor：exit 139，core 落盘
  │ A: s1/s2 cost=1/1（析构前正常）
  │ B: 两次 delete 完成（s2 的 vptr 槽位 = tcache next，safe-linking 异或后的值）
```

**第二步：两个 core 并排断案**（`./run.sh analyze`）：

```text
=====> [analyzeS] smash 案：bt #0 无名帧 + 对象头被签名染色的实证
  │ Program terminated with signal SIGSEGV, Segmentation fault.
  │ #0  0x005a5a5a5a5a5a58 in ?? ()
  │ #1  main () at vptr_smash.cpp:30
  │ pc             0x5a5a5a5a5a5a58    0x5a5a5a5a5a5a58
  ✅ smash：pc = 0x5a5a5a5a5a5a58（0x5a5a… 签名）——vtable 查找跳进了自己写的签名

=====> [analyzeD] dtor 案：vptr 槽位已被 tcache 元数据顶替
  │ #0  0x0000aaaab43f0b24 in main () at dtor_call.cpp:18
  │ 18	    printf("C: cost=%ld\n", s2->cost());        /* ← 崩溃：查表读出垃圾函数指针后跳进去 */
  │ ✅ dtor：s2 的 vptr 槽位 = 0xaaa012716f1e（tcache next，堆外垃圾地址）—— 查表读阶段崩，#0 = main（命名帧）
```

诚实预期：smash 案的签名 pc（0x5a5a…58）与 dtor 案的崩溃行号（dtor_call.cpp:18）稳定；vptr 槽位值（tcache next）每次运行不同。两种 #0 形态的差异是本实验的核心教学点——无名帧与命名帧都属正常，分别对应"跳转崩"与"读表崩"。

## How It Works

### 手动断案：无名帧的三步定性

对 smash 案的 core 手动走一遍（transcript 逐字来自真实会话；地址每次运行不同）。容器里执行 `gdb -q build/vptr_smash cores/smash/core`：

**bt 看形态，pc 看值**：

```text
Program terminated with signal SIGSEGV, Segmentation fault.
#0  0x005a5a5a5a5a5a58 in ?? ()
#1  main () at vptr_smash.cpp:30
(gdb) info registers pc
pc             0x5a5a5a5a5a5a58    0x5a5a5a5a5a5a58
(gdb)
```

#0 无名帧 + pc 恰好是程序自己写进假表的签名值（0x5a5a…58）——定性不需要猜：**谁写过这个值，pc 就跳到谁那里**。#1 的 main 回指调用点（vptr_smash.cpp:30 的 `w->salary()`）。

**`x/i $pc` 确认崩在哪**：

```text
(gdb) x/i $pc
=> 0x5a5a5a5a5a5a58:	<error: Cannot access memory at address 0x5a5a5a5a5a5a58>
(gdb)
```

连反汇编都读不了——pc 所在页根本没映射。这正是"跳转崩"的铁证：执行流已经离开了一切合法地址。

### dtor 案：读表崩的命名帧解读

dtor 案崩在 main 的 `ldr x1, [x0]`——顺着坏 vptr 读表项那一步（三步模型的第二步；第一步读 vptr 已成功，x0 里装的就是坏值）。手动核实三件事：

```text
(gdb) frame 0
#0  0x0000aaaab43f0b24 in main () at dtor_call.cpp:18
18	    printf("C: cost=%ld\n", s2->cost());        /* ← 崩溃：查表读出垃圾函数指针后跳进去 */
(gdb) p s2
$2 = (Session *) 0xaaaab8dae2d0
(gdb) p/x *(void **)s2
$3 = 0xaaa012716f1e
(gdb)
```

`*(void**)s2 = 0xaaa012716f1e`——vptr 槽位已被 tcache next 顶替（delete 后 glibc 把空闲块的"下一个空闲块指针"写进用户区头部，正好覆盖 vptr 槽位）。

这个值是堆外垃圾地址，第二步读表项就缺页——pc 停在 main 的 ldr 指令上，命名帧。

两种形态的合流点：无论无名帧还是命名帧，`x/i $pc` 或反汇编 `main` 都能区分"崩在读表"与"崩在跳转"——**崩法不同，定性同路**。

### 为什么 smash 案要伪造"可读的假表"

初版实验直接 memset 对象头为签名——结果崩在读表阶段（pc 停在 main），无名帧没出现。

原因：vptr 被签名覆盖后，虚调用先要从签名地址**读**表项——签名页未映射，读就崩了。伪造"可读的假表"（静态内存、表项填对齐签名 0x5a5a…58）让读表成功、跳转失败——pc 才真正落进垃圾地址。

这个两阶段结构（读表 → 跳转）正是无名帧与命名帧的分界线。

它也是 vptr 破坏案的定量判据：崩点离 main 越近，破坏越靠近"指针本身"；崩点越远（无名帧），破坏越靠近"表内容"。

## Pitfalls & Q&A

- **现象：`print it`/`print s` 这类对象读取报 cannot access**。多态对象的 pretty-printer（gdb 自动加载的对象显示插件）会沿 vptr 找类型信息，vptr 坏了显示就崩。解法：绕过显示插件，用 `x/1gx this` 或 `p/x *(void**)obj` 直读槽位（本案的做法）。
- **现象：析构后再调用，有时崩有时不崩**。小块 delete 后走 tcache，页仍映射且前 16 字节被元数据覆盖——vptr 槽位的值决定崩法（异或后的值碰巧落在已映射区 → 读表成功、跳转才崩，无名帧；多数落在未映射区 → 读表缺页立刻崩，本案命名帧）。
  解法：mmap 级大对象（项目 9/14 的规模武器）让失效确定性化。
- **现象：bt #1 是 main 但案发行没有指针写操作**。vptr 破坏往往发生在**别的函数**对这块内存的越界写（项目 11 的结构）。解法：两层结论——崩溃点只说"谁在用坏 vptr"，写入者要靠 ASan/valgrind（AddressSanitizer/内存错误检测器，在错误发生当场拦截的工具）或签名值回指。

**Q1：为什么 smash 案的签名要 0x…58 结尾？** arm64 取指要求 4 字节对齐；0x…5a 会直接 SIGBUS（项目 9/8 的老朋友）。伪造表项时对齐校验要顺手做。

**Q2：vptr 是编译器"藏"在对象里的，源码能读到吗？** 源码层不可移植（标准不规定布局），但同一 ABI（应用二进制接口，编译器间约定的二进制布局与调用规范）下 `*(void**)obj` 的地址对账稳定——这是本案取证成立的前提。跨编译器/跨 ABI 的对象布局不保证一致。

**Q3：智能指针怎么避免本案？** `unique_ptr<Worker>`/`shared_ptr` 管住生命周期：delete 后指针自动置空（或出作用域），"析构后再调用"的窗口不存在；vptr 破坏只剩外部越界写一种来源，交给 ASan。

**Q4：dtor 案的 tcache next 为什么是"堆外垃圾地址"？** delete(s1)+delete(s2) 后 tcache 链为 [s2 → s1]，但 glibc 2.32 起写入槽位的 next 指针先与自身地址高位异或（safe-linking，堆指针的防护机制）。

存下的是"半随机"值而非 s1 的裸地址——这正是"堆外垃圾地址"的来源。

它几乎必然落在未映射区，第二步读表项就缺页（#0 停在 main）。

元数据顶替 vptr 槽位，正是 use-after-free 与多态破坏的交叉点。
