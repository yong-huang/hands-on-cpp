# 10 · 四种类型转换与 RTTI

> 四种具名 cast 各司其职（dynamic_cast 两条失败路径实测：指针版 nullptr、引用版抛 bad_cast），const_cast 改真 const 的 UB 现场抓给你看（同一变量两个读数：直接读 20、经指针读 99），最后实测"没有虚函数的类连 dynamic_cast 都编译不过"——RTTI 挂在虚表上。完成后可以按检查强度选对 cast，并说清每种的边界。

## Background

C 风格转换 `(Dog*)pa` 一个语法能干所有事：上行、下行、去 const、位重解释全都接受。

能力大意味着信息零——读代码的人（三个月后的你自己也是）看不出这是一次安全的上行，
还是一场即将炸内存的位重解释。

C++ 的应对是把"转换的意图"拆成四个具名运算符，每个只做一类事、检查强度各不相同。

运行期查类型用 `dynamic_cast`，编译期良性转换用 `static_cast`，去 const 标签用
`const_cast`，位重解释用 `reinterpret_cast`。拆开之后，转换错误从"运行期不知何处崩"
变成"编译期指名道姓"。

本项目除演示四个 cast 的正确用法外，重点实测两条边界：

- `const_cast` 写真 const 对象会发生什么（未定义行为的长什么样）
- RTTI（Run-Time Type Information，运行期类型信息，编译器为多态类型生成的类型描述数据）
  与项目 7 虚表机制的依赖关系

## What

四种 cast 的分工：

- `static_cast`：编译期良性转换（上行＝派生类指针转基类指针；下行＝反方向，要自己保证类型正确；数值转换、`void*` 还原）
- `dynamic_cast`：多态下行（运行期查 RTTI，失败指针版 `nullptr`、引用版抛 `std::bad_cast`）
- `const_cast`：只去掉 const/volatile 标签（写真 const 对象是 UB——undefined behavior，未定义行为）
- `reinterpret_cast`：纯位重解释（不转换值、不检查，用于硬件与 ABI 场合）

![四种 cast 的检查强度梯度：dynamic_cast 最强，C 风格 (T)x 全能但无意图](images/casts.svg)

上图怎么读：左列按检查强度从高到低排列四个具名 cast，右列是本实验的四条实测证据（RTTI 依赖虚表、无虚类的编译拒绝、UB 两路读数、两条失败路径）——每个结论都有对应步骤的输出支撑。底部速记条是选型口诀。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/core/10_casts/images/casts.html)
> （或本地打开 [`images/casts.html`](images/casts.html)）。

心智模型：把四种 cast 想成四种安检等级——`dynamic_cast` 是全身扫描（运行期验明正身），
`static_cast` 是 X 光（编译期看轮廓，藏没藏东西它不管），`const_cast` 是撕标签（撕了真
禁区的封条进去乱动就是 UB），`reinterpret_cast` 是闭眼过闸（闸口不检查）。

失效边界：安检等级越高越慢——`dynamic_cast` 每次都要查类型信息，热路径上先用
`static_cast` + 自证类型正确是常见取舍。

## When to Use

- 基类指针转派生类且"不确定实际类型"：必须 `dynamic_cast`，用指针版 + 判空（或引用版 + 捕获异常）
- 已知类型正确、数值转换、`void*` 还原：`static_cast`（配合注释说明"为何已知"）
- 调老接口被 const 挡住：`const_cast` 只去标签，绝不写真 const 对象
- 与 C 库/硬件寄存器/序列化字节流打交道：`reinterpret_cast`，范围控制到最小

何时不用：能用上行转换就不下行（接口设计让 `virtual` 分发替代类型判断，见项目 7 的多态）；C 风格 `(T)x` 一律不用（四件事全能做、抹掉意图、无法 grep 检索）；`dynamic_cast` 频繁出现通常是设计味道——先想虚函数是否该承担这份分发。

| 转换需求 | 正确选择 | 检查强度 |
|:---|:---|:---|
| 多态下行，类型不确定 | `dynamic_cast`（指针/引用） | 运行期查 RTTI |
| 上行 / 数值 / `void*` 还原 | `static_cast` | 编译期类型核对 |
| 去 const 标签 | `const_cast` | 无（改真 const = UB） |
| 位重解释 | `reinterpret_cast` | 无 |
| 兼容旧代码的"全能" | `(T)x` C 风格 | 无，意图不可见——禁用 |

## Quick Start

前置条件：macOS 自带 Apple clang，无需安装。所有命令在本目录执行，产物落在 `build/` 与 `logs/`。
下文输出块均为节选：脚本打印的 `=====>` 步骤头与 ✅ 汇总行不再重复出现。

### 第一步：四种 cast 各司其职

命令 `./casts.sh demo`：

```text
捡球
捡球
dynamic_cast<Dog*> 对 Cat 期望 → nullptr（指针版失败路径）
dynamic_cast<Cat&> 对 Dog → 抛 std::bad_cast（引用版失败路径）
const_cast 后读值：42（只读不改，写真 const 是 UB）
const_cast 写回原可写对象：8
汪
reinterpret_cast 得到的地址位型：0x16f84e7b0（与 &writable 一致）
捡球
C 风格 (Dog*)pa 也能编译——但抹掉了转换意图与安全性检查
```

（地址值每次运行不同。）两条失败路径都在实测里：`dynamic_cast<Cat*>` 得 `nullptr`，
`dynamic_cast<Cat&>` 抛异常——同一语义的两种失败表达，指针版用于"可选"场景，引用版用于
"必须是"场景。

`const_cast` 两行对照：只读合法；写回"对象本身可写"的引用合法且生效。

### 第二步：const UB 现场

命令 `./casts.sh ub`：

```text
直接读 local_const = 20（可能被编译器折叠成旧值）
经指针读 *hacked     = 99（内存里的新值）
两路不一致 = UB 的典型症状：同一变量两个读数
```

对真 const 对象写入后，直接读走了编译期折叠的旧值、经指针读走了内存里的新值——**同一变量
两个读数**。

这就是未定义行为（undefined behavior，标准不规定结果，编译器可以假设它不会发生从而优化掉
你的写入）的典型长相；换个编译选项可能直接段错误。正确用法只有一种：去标签后**只读不写**。

### 第三步：无虚函数拒绝 dynamic_cast

命令 `./casts.sh novirtual`：

```text
  │ no_virtual.cpp:8:12: error: 'Plain' is not polymorphic
```

没有虚函数的类没有虚表（项目 7），RTTI 无处安放，`dynamic_cast` 直接编译拒绝——报错原文
在 `logs/dyncast_nonpoly_error.txt`。

这从反方向证明了运行期成本的来源：每次转换都要沿虚表找到类型信息比对。

`./casts.sh all` 依次跑完三步；查看完 `logs/` 后运行 `./casts.sh clean` 清理。

## How It Works

dynamic_cast 的运行期机制一句话：沿对象的 vptr 找到虚表，虚表旁挂着 typeinfo（类型描述，
含继承树），下行转换时比对"实际类型是不是目标类型的派生类"——通过则给地址（必要时带偏移
调整，见项目 8），不通过按指针/引用两种语义失败。

三个推论全部有实测：无虚函数的类编译拒绝（第三步）；转换有多态开销（热路径慎用）；多重
继承下的跨偏移转换自动做地址调整（项目 8 的 `Base2*` 偏移由此机制处理）。

static_cast 的"良性"边界：上行永远安全；下行只核对"继承关系存在"，不核对"对象实际是
这个派生类"——把指向 Cat 的 `Animal*` 转成 `Dog*` 也能编译，运行期访问 `fetch()` 就是 UB。

自证手段：构造约定保证（调用前已判型）或改用 dynamic_cast。

const_cast 的合法使用面只有一条：引用/指针本身带 const 而底层对象可写（如老接口参数漏了
const、容器内部存 const 视图）。

它不改变对象的常量性——真 const 对象写不进去（第二步 UB 实测），假 const 写了也合法
（第一步写回 8 实测）。

## Pitfalls & Q&A

- **现象：`static_cast` 下行后访问成员偶发崩溃或数据错乱**。原因：static_cast 不查运行期类型，指向 Cat 的指针转成 `Dog*` 照样"成功"。解法：类型不确定的下行一律 `dynamic_cast`；类型确定时在注释里写明依据（谁保证的）。
- **现象：`const_cast` 写真 const，有的机器崩溃、有的机器读出旧值**。实测：直接读 20（折叠）与经指针读 99（内存）并存。原因：UB 无标准结果，编译器有权假设"const 不会变"而做常量折叠。解法：只去标签不写对象；需要可写的"逻辑只读"数据，用 `mutable`（允许在 const 对象里修改的成员修饰符）。
- **现象：频繁 dynamic_cast 的分发代码又长又慢**。原因：每次都查 RTTI 比对继承树，且分支爆炸。解法：优先虚函数多态（项目 7）；类型固定的分支用 `static_cast` + 注释；真正需要按类型分派的场景考虑 visitor 模式。

**Q1：`dynamic_cast` 指针版和引用版失败行为为什么不同？** 指针版失败返回 `nullptr`——调用方可以判空走备选路径（"可选"语义）；引用版没有空值可用，只能抛 `std::bad_cast`（"必须"语义）。实测两版行为分别对应第三步与第一步的输出。

**Q2：为什么说 C 风格转换"抹掉意图"？** `(Dog*)pa` 在四种语义里自动挑一个能编译的——
读者与编译器都不再知道原意，且它不做运行期检查，等于"static/reinterpret/const 的随机
组合"。具名 cast 让意图与检查强度显式可见，也让代码检索成为可能。

**Q3：RTTI 可以关掉吗？** 可以：编译选项 `-fno-rtti` 下 `dynamic_cast` 与 `typeid` 不可用（游戏/嵌入式为省体积常关）。此时多态下行要自建类型标签（枚举 + static_cast）或 visitor。本清单默认开启 RTTI；知道这个开关的存在即可，不必现在练习。
