# 27 · C++ 符号断案：demangle 与 pretty-printer

> C++ 的 core 现场自带两层"密码"：函数名被 name mangling（名字修饰）编码成 `_Z11audit_batchIiE…`，容器对象被 pretty-printer 包装成 `std::vector of length 3, capacity 4 = {…}`。本实验用同一个 SIGSEGV 现场演示四种取证姿势——① 拿 mangled 名经 `c++filt` 翻译并与 gdb 自己的 demangler 对账；② pretty-printer 开/关对照；③ 关掉 pretty 后按 `_M_impl` 内部字段手动取证；④ `set print demangle off/on` 的 bt 帧对照。与项目 26 衔接：无符号二进制里 libstdc++ 的帧名仍可读（动态符号表 strip 不掉），mangled 名本身就是线索。

## Background

前 26 个实验的 bt 已经出现过大量 C++ 符号：`std::terminate()`、`__gnu_cxx::__verbose_terminate_handler()`——这些可读名字是 gdb **默认 demangle** 的产物。

两套"包装"同时在工作：编译器把重载/模板函数编码成唯一符号名（否则链接器无法区分同名函数）；gdb 加载 core 时自动挂载 libstdc++ 的 Python pretty-printer，把容器内部结构翻译成人话。默认输出很友好，但两层包装都会**隐藏原始证据**——mangled 名藏着模板参数，pretty 输出藏着堆指针。

只看默认输出，你不知道 `audit_batch<int>` 在符号表里叫什么（无法 nm/addr2line 交叉对账），也看不到 vector 的三指针布局（排查容器自身被破坏时必须看裸内部）。本案把两层包装都拆开看一遍。

## What

一个模板函数审计路径踩空指针的现场，四种姿势拆包装：

| 姿势 | 命令 | 拆掉什么包装 |
|:---|:---|:---|
| ① demangle 对账 | `set print demangle off` + `c++filt` | 函数名的可读化——拿回符号表真名 |
| ② pretty on/off | `disable pretty-printer .*libstdc` | 容器的"人话翻译"——拿回 `_M_impl` 裸结构 |
| ③ 裸内部取证 | `p v._M_impl._M_start` 等 | 直接按内部字段读 size/capacity/元素 |
| ④ bt 帧对照 | `set print demangle off/on` | 同一现场两种帧名并列 |

四种姿势的全景与两条破译支线：

![C++ 符号断案四姿势：g++ 编译出 mangled 符号 → SIGSEGV core → 名字破译（bt demangle off → c++filt → 签名一致）与容器破译（pretty-printer 开 → 关 → 裸内部对账）](images/cpp_symbols.svg)

上图怎么读：主路径是名字破译线——core 的 bt 拿 mangled 帧（姿势四），c++filt 翻译后与 gdb info symbol 对账一致（姿势一）；分支是容器破译线——pretty-printer 开给工程化输出（姿势二），关掉后 `_M_impl` 三指针裸结构现形、与 pretty 输出逐项对账（姿势三）。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/gdb_dump/27_cpp_symbols/images/cpp_symbols.html)
> （或本地打开 [`images/cpp_symbols.html`](images/cpp_symbols.html)）。

## When to Use

三件事发生时，四种姿势直接用：

- bt 帧名可疑（模板函数显示成一行乱码，或要拿真名去 nm/addr2line 交叉对账）——姿势一/四
- 容器内容与预期不符，怀疑容器自身元数据被写坏（迭代器失效、堆溢出）——姿势二/三
- pretty-printer 输出被"修饰"得看不到指针与容量细节，需要裸证据——姿势三

什么时候不需要：只关心"崩在哪一行、变量值多少"，默认输出已经够用——四种姿势是深挖工具，不是每次必经的流程。

| 现场特征 | 首选姿势 | 项目 |
|:---|:---|:---|
| bt 全是 `?? ()` 但 libc/libstdc++ 帧有名 | 从库名帧定位线索 + c++filt | 项目 26 + 本案 |
| 帧名可读但要符号表真名 | `set print demangle off` + c++filt | 本案姿势一 |
| 容器 size/capacity 与预期矛盾 | 关 pretty 读 `_M_impl` | 本案姿势三 |

## Quick Start

前置条件：docker 与 gdb-lab:ubuntu24 镜像已就绪（构建见仓库根 docs/gdb-core-dump.md 的「环境配置」）。宿主机执行 `./run.sh all`，脚本自动进容器。

**第一步：真实触发 SIGSEGV**（`./run.sh crash`）：

```text
=====> [crash] 模板函数审计路径踩空指针：SIGSEGV 真实生成 core
  ✅ cpp_symbols：exit 139，core 落盘
  ---- 程序自述（stdout 原文） ----
  │ [batch] numbers: 3 项待审
  │ [audit] numbers: 快照 3 项，取阈值
```

**第二步：四种姿势取证**（`./run.sh analyze`，节选；完整输出见 logs/）：

```text
=====> [bt-compare] 姿势四：set print demangle off/on，同一现场两种帧名
  ✅ mangled 帧：_Z11audit_batchIiEiPKcRKSt6vectorIT_SaIS3_EEPKi
  ✅ demangled 帧：audit_batch<int>

=====> [demangle] 姿势一：c++filt 翻译 mangled 名，与 gdb 自己的 demangler 对账
  │ int audit_batch<int>(char const*, std::vector<int, std::allocator<int> > const&, int const*)
  ✅ 一致性断言通过：c++filt 与 gdb 的 demangler 对同一符号给出相同签名

=====> [pretty] 姿势二：pretty-printer on/off 对照（组名 libstdc++-v6）
  ✅ pretty 版：std::vector of length 3, capacity 4 = {100, 200, 300}
  ✅ 裸版：_Vector_base/_M_impl/_M_start/_M_finish/_M_end_of_storage 全部现形

=====> [internals] 姿势三：关掉 pretty 后按内部字段取证（与 pretty 输出对账）
  ✅ 对账成立：length 3 / capacity 4 / {100,200,300} 与姿势二的 pretty 输出一一对应
```

诚实预期：pretty 输出是 `capacity 4` 不是 `capacity 3`——3 次 push_back 让容量走 1→2→4 的倍增路径，length 与 capacity 的差值本身就是证据（姿势三会算给你看）。地址（0xaaaa…）随 ASLR 每次运行不同；崩溃行 cpp_symbols.cpp:40 恒定。

## How It Works

### Itanium ABI name mangling：为什么函数名被编码

C++ 允许重载与模板：`process_batch<int>` 与 `process_batch<std::string>` 共用源码名，但链接器要求符号唯一——编译器把命名空间、函数名、参数类型编码进符号名（Itanium ABI 是 gcc/clang 在非 Windows 平台的标准）。实测对照（transcript 逐字来自 logs/demangle.txt）：

```text
_Z13process_batchIiEvPKcRKSt6vectorIT_SaIS3_EE   （bt demangle off 的 #1 帧）
void process_batch<int>(char const*, std::vector<int, std::allocator<int> > const&)   （c++filt 翻译）
```

人工速读：`_Z` 是 C++ mangled 前缀；`13process_batch` = 长度 13 + 名字；`IiE` = 模板参数 `<int>`；`vPKcRKSt6vectorI…` = 参数表 `(char const*, std::vector<int> const&)`（`St6vector` 即 `std::vector`）。main 是 C 链接风格，不 mangle——bt 里它永远是裸名。

### c++filt 与 gdb demangle：一个 demangler，两个入口

`c++filt` 是命令行工具（binutils），stdin 进 mangled 名、stdout 出可读名——不需要 gdb 会话，CI 里批量翻译符号表很方便。gdb 的 demangle 是同一套 libiberty demangler 的进程内入口。本案的对账断言就是两者互证：`info symbol <帧PC>` 输出 `int audit_batch<int>(char const*, …) + 184 in section .text`，前缀与 c++filt 输出**逐字一致**（run.sh 用 grep -F 断言）。注意 bt 默认只显示短名 + 实参值，不含返回类型——要与 c++filt 全签名对账，用 `info symbol`。

### pretty-printer：随 libstdc++.so.6 挂载的 Python 脚本

gdb 加载 core 时把 libstdc++.so.6 映射进来，自动执行其附带的 Python 脚本（auto-load 机制），向该 objfile 注册名为 `libstdc++-v6` 的 printer 组——本案 logs/pretty.txt 里 `info pretty-printer` 的输出可见：`objfile /lib/aarch64-linux-gnu/libstdc++.so.6 pretty-printers: libstdc++-v6`。所以 printer 的有无取决于**库是否作为动态对象加载**：动态链接的程序开箱即用；`-static` 链接（libstdc++ 代码编进主二进制、不加载 .so）时 printer 不会注册，`print v` 直接是 `_M_impl` 裸结构——此时姿势三就是常规读法。

### 四种姿势各自何时用

- **姿势一**（c++filt）：要拿符号表真名做交叉对账——nm、addr2line、符号服务器检索都吃 mangled 名。
- **姿势二/三**（pretty 开关 + 裸内部）：怀疑容器自身被破坏。pretty 输出隐藏三指针与堆地址；`_M_start`（数据头）、`_M_finish - _M_start`（size）、`_M_end_of_storage - _M_start`（capacity）、`_M_start[0]`（首元素）才是原始证据。
- **姿势四**（bt 对照）：读别人贴的 bt 时快速切换帧名形态，一行命令，不改任何状态。

## Pitfalls & Q&A

- **现象：`disable pretty-printer glob libstdc++-v6` 报 `0 printers disabled`，print 仍是 pretty 形态**。gdb 15 的 locator 是**纯正则**且按前缀匹配：第一个参数匹配 objfile 路径，第二个匹配 printer 组名；组名 `libstdc++-v6` 里的 `++` 是正则元字符。解法：按 objfile 正则定位——`disable pretty-printer .*libstdc`（实测输出 `1 printer disabled / 1 of 2 printers enabled`，剩余 1 个是全局 builtin）。
- **现象：`set print demangle off` 后 bt 帧名变成 `_Z11…`，但参数栏 `batch=` 仍显示 `std::vector of length…`**。demangle 与 pretty-printer 是两套独立开关——帧名走符号 demangle，参数值走 pretty-printer。解法：按需分别开关，这正是姿势四与姿势二互不干扰的原因。
- **现象：c++filt 的输出和 bt 帧显示"对不上"**。bt 帧是短名 + 实参值（`audit_batch<int> (label=…, threshold=0x0)`），c++filt 是完整签名（含返回类型 `int`）。解法：对账走 `info symbol`（给完整签名），bt 对照只看函数名部分。

**Q1：为什么 strip 后的无符号二进制，bt 里 libstdc++/libc 帧仍有名字？** strip 只剥**主二进制**。动态库自己导出的函数（libc 的 `__libc_start_call_main`；libstdc++ 的 `std::terminate`/`__cxa_throw` 这类编在库内的非模板函数）名字来自库的动态符号表（.dynsym，运行时链接必需，strip 不碰）——实测 `readelf -W --dyn-syms /lib/…/libstdc++.so.6 | grep __cxa_throw` 可查到。但**模板实例**（`vector<int>::push_back`、本案的 audit_batch）是编译器在用户二进制里实例化的弱符号，不在库导出表里（实测：库 .dynsym 中 vector 符号 0 个，用户二进制 26 个弱符号）——`strip --strip-debug --strip-unneeded` 后本案 bt 三帧全部变 `?? ()`。所以无符号 core 的线索 = 动态库帧名（开箱即读）+ 任何来源的 mangled 名（c++filt 是纯字符串变换，不需要符号表）+ 主二进制地址（配分离符号，项目 26）。

**Q2：pretty-printer 会不会"骗人"？** 输出本身是真的，但它是**修饰过的视图**：`std::vector of length 3, capacity 4 = {100, 200, 300}` 不显示 `_M_start` 指针、不显示三指针布局是否自洽。容器被写坏时（如 `_M_finish` 越过 `_M_end_of_storage`），printer 可能给出错误元素或直接抛 Python 异常——裸内部（姿势三）才是元数据级证据。验证：对同一对象先 `print v` 再 `print v._M_impl`，对照两份视图。

**Q3：`-static` 链接或自定义 allocator 时 pretty-printer 失效怎么办？** 本案实测 printer 注册在 `objfile /lib/…libstdc++.so.6` 这个对象上（logs/pretty.txt 的 `info pretty-printer` 输出）——`-static` 把 libstdc++ 代码编进主二进制、这个 objfile 不出现，auto-load 无从触发。容器实测同一程序两版对照：动态版 `print v` = `std::vector of length 2, capacity 2 = {100, 200}`，-static 版 `print v` = `_M_impl` 裸结构且 `info pretty-printer` 只剩 builtin 组。自定义 allocator（`std::vector<int, MyAlloc>`）改变了模板参数，printer 可能不匹配、同样落回裸结构。验证：对目标二进制 `gdb -batch -ex 'print v'` 看输出是否已是 `_M_impl` 形态。两种情形都指向同一备份技能：**会读 `_M_impl` 就不依赖 printer**。

**Q4：mangled 名怎么快速人工读？** 记四个构件：`_Z`（前缀）、`N…E`（嵌套名/命名空间，如 `NSt6vectorIiSaIiEE` = `std::vector<int, allocator<int>>` 的成员）、`I…E`（模板参数）、`R/i/P/K`（引用/整型/指针/const）。但人工读是兜底——第一动作永远是 `echo <名字> | c++filt`；gdb 会话里则是 `set print demangle off` + `info symbol`。验证：`echo _ZNSt6vectorIiSaIiEE9push_backERKi | c++filt` 输出 `std::vector<int, std::allocator<int> >::push_back(int const&)`（nm 符号表实测名）。
