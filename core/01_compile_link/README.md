# 01 · 编译链接全流程：从 .cpp 到可执行文件

> 把 IDE 的"运行"按钮拆开：预处理、编译、汇编、链接四个阶段逐个观察，亲手制造 undefined symbol 与 duplicate symbol 两类链接错误，再用 nm 解剖符号表，验证 static / extern / inline 三种写法的真实可见范围。完成后可以独立定位跨文件链接报错。

## Background

写完一个多文件 C++ 程序，最常见的操作是在 IDE 里按下"运行"按钮：源代码进去，程序结果出来，中间过程完全黑盒。

黑盒的代价在第一次撞上链接报错时出现：`Undefined symbols` 或
`duplicate symbol` 这类报错没有文件名、没有行号，作者不知道该改哪一处，
也分不清是语法问题还是别的什么——而这类报错在多人协作、多模块工程里最常见。

解决办法是把黑盒拆开。`clang++` 这个命令实际是一个编译驱动（compiler driver，按固定顺序调用各阶段工具的入口程序），它按预处理、编译、汇编、链接的顺序推进，每个阶段都有独立的命令行开关和产物。拆开之后，每类报错都能定位到具体阶段和具体符号。

## What

编译链接全流程，指把 `.cpp` 源码变成可执行文件的四个阶段：预处理（-E，纯文本展开）、
编译（-S，翻译为汇编）、汇编（-c，生成目标文件 .o）、链接（合并 .o 并补齐引用）。
每个 .cpp 是一个独立的编译单元（translation unit，展开头文件后送进编译器的
独立文本单位），直到链接期才互相见面。

心智模型：把全局函数与变量在二进制世界的名字称为符号（symbol），链接器就是清算所——
main.o 开出欠条（U），math_utils.o 持有货物（T），链接器把欠条兑现成实现体。

但和"欠条必须一一对应"的直觉不同的是：inline 函数允许在多个编译单元各有一份
定义，链接器取其一，不算违约；对同一非 inline 符号定义两次才是违约（duplicate symbol）。

![编译四阶段管线：两个编译单元各自经过预处理、编译、汇编，在链接器合流](images/compile_link.svg)

上图怎么读：两条水平泳道是两个独立推进的编译单元，主路径沿 main.cpp → .i → .s → main.o → 链接器 → demo 走；math_utils.o 上的小写 `t` 标记与 main.o 上的 `U` 标记是理解两类链接报错的钥匙。下方两张结论卡分别对应符号可见性与两类报错。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/core/01_compile_link/images/compile_link.html)
> （或本地打开 [`images/compile_link.html`](images/compile_link.html)）。

## When to Use

拆阶段手动构建在三件事发生时最有价值：

- 撞上 undefined / duplicate symbol 报错，需要判断是"少了定义"、"多了定义"还是"写错了符号名"
- 决定一个函数或变量的定义放头文件还是 .cpp 文件
- 排查"改了 A 文件、报错却指向 B 文件符号"这类跨文件问题

日常写单文件练习脚本时不需要拆阶段：`clang++ main.cpp` 编完即得 `a.out`（不指定 -o 时编译器的默认输出名），`./a.out` 直接运行。多文件工程的日常构建交给构建系统，手动四阶段用于学习期建立直觉与事故定位。

| 构建方式 | 差异 | 什么时候选它 |
|:---|:---|:---|
| IDE 一键构建 | 全自动，不可见中间产物 | 日常开发 |
| make / CMake | 按依赖增量执行四阶段 | 多文件工程管理 |
| 手跑四阶段 | 每阶段产物可单独检查 | 学习原理、定位链接报错（本实验） |

## Quick Start

前置条件：macOS 自带 Apple clang 与 nm，无需安装任何东西。所有命令在本目录执行。

**第一步：四阶段拆解**，产物落在 `build/` 目录，命令 `./compile_link.sh stages`：

```text
=====> [stage-1] 预处理 (-E)：展开 #include 与 #pragma once，得到纯 C++ 文本 .i
  ✅ 9 行源码 →      729 行 .i（膨胀全部来自头文件展开）
  ...
=====> [stage-3] 汇编 (-c)：.s → 目标文件 .o（本机 Mach-O 二进制半成品）
  ✅ 生成 build/main.o、build/math_utils.o；此时 add/g_calls 只有引用登记（欠条），没有实现体
  ...
=====> [run] 运行成品：链接器已把调用与实现接上
add(1,2)  = 103 (g_calls=1)
twice(21) = 42 (inline，定义随头文件进入本编译单元)
```

（节选）9 行 main.cpp 展开成 729 行 .i，膨胀全部来自 `<cstdio>` 与 `math_utils.h` 的文本展开；最终程序打印 `103`（1+2+static 函数返回的 100），证明跨文件符号解析成功。

**第二步：制造两类链接错误**，报错原文落盘 `logs/`，命令 `./compile_link.sh errors`：

```text
  │ Undefined symbols for architecture arm64:
  │   "missing_function(int)", referenced from:
  │       _main in broken_ref.o
  │ ld: symbol(s) not found for architecture arm64
  ...
  │ duplicate symbol '_g_calls' in:
  │     /Users/hyhit/Desktop/workspace/projects/hands-on-cpp/core/01_compile_link/build/math_utils.o
  │     /Users/hyhit/Desktop/workspace/projects/hands-on-cpp/core/01_compile_link/build/broken_dup.o
  │ ld: 1 duplicate symbols
  ...
```

两个报错都发生在链接期：第一类有声明、无定义（欠条无人兑现）；第二类同一符号两处定义，违反 ODR（One Definition Rule，一个非 inline 符号在整个程序中只允许有一个定义）。duplicate 块里两行 .o 的列出顺序在不同运行中可能互换，以实际输出为准。

**第三步：解剖符号表**，验证三种写法的可见范围，命令 `./compile_link.sh symbols`：

```text
  ---- nm -g build/math_utils.o | c++filt ----
  │ 0000000000000000 T add(int, int)
  │ 0000000000000098 S _g_calls
  ...
=====> [nm-2] static 函数的符号长什么样：local（小写标记），链接器不拿它对外解析
  │ 000000000000004c t secret_offset()
  ...
  ---- nm build/main.o | c++filt（节选）----
  │                  U add(int, int)
  │                  U _g_calls
  ...
  ---- nm build/demo | c++filt（节选）----
  │ 00000001000005c4 T add(int, int)
  │ 0000000100000530 T _main
```

`./compile_link.sh all` 依次跑完三步；产物留给读者解剖，解剖完再 `./compile_link.sh clean` 清理。

## How It Works

四阶段各自只做一件事，产物形态决定排障手段：

1. **预处理（-E → .i）**：纯文本操作——递归展开 `#include`、消解条件编译、删除注释。它不知道任何 C++ 语法，所以"声明写错了"在这一步查不出来。Quick Start 里 9 行变 729 行的现象就来自这里。
2. **编译（-S → .s）**：把 .i 翻译成汇编文本。符号以修饰名（mangled name，把函数名与参数类型编码成唯一标识的写法，如 `add(int,int)` → `__Z3addii`）出现——C++ 重载共存靠的就是它。输出块里的 nm 命令都接了 c++filt（把修饰名还原为 C++ 原名的工具），所以你看到的是 `add(int, int)` 而不是 `__Z3addii`。
3. **汇编（-c → .o）**：产出目标文件 .o（Mach-O 格式的二进制半成品；Mach-O 是 macOS 侧目标文件与可执行文件的二进制格式，Linux 侧的对应格式叫 ELF）。此时本单元的实现体已成形，外部引用全部记为欠条。
4. **链接**：合并所有 .o，把每个 U 欠条换成对应的实现体；欠条兑现不了即 undefined symbol，货物重复即 duplicate symbol。

符号表字母含义（nm 输出首列；C 符号带前导 `_` 是 Mach-O 的 ABI 约定——ABI 即 Application Binary Interface，二进制层面的命名与调用布局约定；Linux 侧的 ELF 格式不加此前缀）：

| 字母 | 含义 | 本实验对应 |
|:---|:---|:---|
| `T`（大写） | 对外文本符号，链接期可用 | `add`、`twice`、`_main` |
| `t`（小写） | 文件私有符号，链接器不对外解析 | `static secret_offset()` |
| `S` / `D` | 对外数据符号 | `_g_calls` |
| `U` | 未定义引用（欠条） | 链接前 main.o 里的 `add`、`_g_calls` |

三种写法的行为：`extern` 声明 + 一处定义；`static` 压成小写 local，别的单元引用
不到；`inline` 定义可随头文件复制进每个单元（链接器取一）。头文件只放声明与 inline
定义，变量定义落 .cpp；放头文件会每单元复制一份，触发 duplicate symbol。

## Pitfalls & Q&A

- **现象：`nm` 默认列表里能看到 static 函数，误以为 static 泄漏了符号**。原因：BSD nm 与
  GNU nm 默认都会列出 local 符号（小写标记），真正的对外可见性看字母大小写。
  解法：确认 static 不对外，用 `nm -g`（两个平台都只列对外符号）查不到它即是证据。
- **现象：`broken_ref.o` 单独编译通过，链接才报错**。原因：编译器只认声明，从不检查
  定义是否存在；链接器是唯一核对全局一致性的环节。
  解法：把链接报错当"所有文件的总检查结果"来读，先看符号名，再找引用者。
- **现象：头文件里写了 `int g_calls = 0;`，链接报 duplicate symbol**。原因：每个包含
  该头文件的编译单元各复制一份定义。
  解法：头文件放 `extern int g_calls;`，定义放一个 .cpp；或 C++17 起 `inline int g_calls = 0;`。

**Q1：`extern "C"` 是干什么的？** 关闭名字修饰，让符号按 C 规则命名，用于链接 C 编译器
产出的库。不加它，链接器拿 `__Z3addii` 去找叫 `add` 的符号，必然落空。

**Q2：`static` 和 `inline` 都"每文件一份"，为什么一个报错一个不报？** 链接性不同：
`static` 是 internal linkage（不进对外符号表），多份定义互不相识；`inline` 是 ODR 豁免，
多份定义视为同一实体。判断标准是符号表字母——`t` 还是 `T`。

**Q3：为什么模板实现必须放头文件？** 模板在使用时才实例化，编译器必须看到完整定义
才能生成代码——与普通函数"声明即可调用"相反。同一逻辑的进阶练习见清单项目 15
（手写 Stack&lt;T&gt;）。

**Q4：为什么输出里 `_g_calls` 带下划线、`add(int, int)` 不带？** C 符号按 ABI 约定
加前导 `_`（`_g_calls`、`_main`），c++filt 还原 C++ 修饰名时不补这个前缀，所以两种
名字混排。Linux ELF 侧两者都无前导下划线。
