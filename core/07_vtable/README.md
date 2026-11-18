# 07 · 解剖 vtable：虚函数机制与对象内存布局

> 用打印法直接读出对象首 8 字节的 vptr 与虚表项地址，经虚表调用验证"表项就是实现地址"；实测无虚析构的 delete 如何漏掉派生类析构；看构造/析构中虚调用逐层降级；再用七条 static_assert 固化"vptr 每对象一个、每类一份、不随虚函数个数增长"。完成后可以徒手画出单继承对象布局图，说清动态绑定的完整链路。

## Background

没有虚函数时，"调用哪个函数"在编译期就能定死：编译器按指针的静态类型直接生成调用。
一旦基类指针指向派生类对象，静态类型与对象实际类型（动态类型）不再一致，按静态类型调用
就会调错函数。

C++ 的解法是运行期补一层查表机制：每个含虚函数的类生成一张函数指针表（vtable），每个
对象的头部塞一个指向本类表的指针（vptr）。调用 `p->f()` 时编译器生成"经 p 的 vptr 查表、
按表项跳转"的代码——这就是动态绑定（dynamic binding，运行期按动态类型决定调用哪个实现）。

这套机制讲得出画得出，多态（同一句 `p->f()`，作用在不同实际类型的对象上就执行不同版本的
函数）的一切行为（含虚析构、构造期降级）都有据可查。

本项目不满足于背结论：直接把 vptr 和表项打印出来，与 override 函数的行为一一对应。

## What

vtable（虚函数表，virtual table）是编译器为每个含虚函数的类生成的只读函数指针数组，第 N 项
对应类的第 N 个虚函数（声明顺序）；vptr（虚表指针）是对象头部的隐藏指针，指向本类的表。

动态绑定的完整链路：`p->f()` → 取 `*p` 首 8 字节得 vptr → 查表取第 0 项 → 间接调用。
纯虚函数（`virtual void f() = 0;`）只占一个表项不给实现，含纯虚函数的类是抽象类，不能实例化。

![vtable 机制：对象的 vptr 指向本类虚表，虚表项指向实现地址，未覆盖项沿用基类实现](images/vtable.svg)

上图怎么读：左栏两个对象各带一个 vptr（实测地址），中栏是各自的虚表，右栏是函数实现——
Derived1 的 vtbl[1] 沿用 Base::g 正是"继承未覆盖"的表现，Derived2 的 [1] 项已换成自己的
实现。三张结论卡分别是布局实测、构造/析构降级、无虚析构的代价。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/core/07_vtable/images/vtable.html)
> （或本地打开 [`images/vtable.html`](images/vtable.html)）。

心智模型：把 vtable 想成每家餐厅一张固定菜单（类级、只读），vptr 想成顾客手里的取餐牌
（对象级、指向所属餐厅）——同一餐厅的顾客拿同一版菜单，点同一道菜上同一份菜。

失效边界：这张"菜单"是编译器的实现约定而非标准承诺（打印法读它属实现层窥视）；单继承下
首 8 字节是 vptr，多重继承会有多个 vptr（见项目 8），别把"每对象一个 vptr"绝对化。

## When to Use

理解 vtable 直接服务三件事：

- 画对象布局图：给定类层次，能算出 sizeof 与成员偏移——判断内存占用、缓存友好性的基本功
- 排查多态 bug：构造/析构中虚函数"不生效"、基类析构漏掉派生类部分，根源都在 vptr 的换表时机
- 性能判断：虚调用比直接调用多一次查表间接寻址；热路径（被高频执行的代码路径）是否要去
  虚化（编译器证明对象实际类型唯一时，把虚调用改回直接调用）可借 final/模板实现，有据可依

反向边界：不需要多态的类不必付 vtable 代价（空类 1 字节、无虚类按成员对齐）；"所有类都该有虚析构"也不对——不被基类指针删除的类（值语义、容器内直接存放）无需虚析构开销。

| 场景 | 机制行为 | 依据 |
|:---|:---|:---|
| 正常运行期 `p->f()` | 按动态类型查表调用 | 本实验 dump 步骤实证 |
| 基类构造/析构中调用 `f()` | 按当前构造层查表（降级） | ctor-vcall 步骤实证 |
| `delete` 基类指针 | 析构函数是否虚决定析构链 | dtor 步骤两版对比 |
| `sizeof` 含虚类 | +8（一个 vptr），与虚函数个数无关 | layout 步骤七条断言 |

## Quick Start

前置条件：macOS 自带 Apple clang，无需安装。所有命令在本目录执行，产物落在 `build/` 与 `logs/`。
下文输出块均为节选：脚本打印的 `=====>` 步骤头、`⚠️` 说明行与 ✅ 汇总行不再重复出现。

### 第一步：打印法解剖

命令 `./vtable.sh dump`：

```text
d1a vptr=0x1005e0010  vtbl[0]=0x1005dc858  vtbl[1]=0x1005dc880
d1b vptr=0x1005e0010  vtbl[0]=0x1005dc858  vtbl[1]=0x1005dc880
d2  vptr=0x1005e0098  vtbl[0]=0x1005dca04  vtbl[1]=0x1005dca2c
  ...
d1a vtbl[0] 调用 →  Derived1::f
d1a vtbl[1] 调用 →  Base::g
d2  vtbl[0] 调用 →  Derived2::f
d2  vtbl[1] 调用 →  Derived2::g
```

（地址值每次运行不同，重点看关系：d1a 与 d1b 的 vptr 相同——同类型共享一张表；d2 的 vptr 不同——另一张表。经虚表调用 d1a 表 [0] 项输出 `Derived1::f`、[1] 项输出 `Base::g`——表项就是实现地址，未覆盖项沿用基类实现。）

### 第二步：虚析构现场

命令 `./vtable.sh dtor`，同一句 `delete 基类指针` 两版对比：

```text
  DerivedDtor 构造（extra = 20 个 int）
  ~BaseDtor
derived_dtors=0
  ...
  DerivedDtor 构造（extra = 20 个 int）
  ~DerivedDtor（释放 extra）
  ~BaseDtor
derived_dtors=1
```

非虚析构版 `~DerivedDtor` 一次没跑，Derived 特有的堆资源 `extra` 泄漏；虚析构版析构链完整
`~DerivedDtor → ~BaseDtor`。

泄漏检测口径是析构计数（macOS 无 LSan——LeakSanitizer，编译器内建的内存泄漏检测器；
Linux 上 ASan（AddressSanitizer，编译器内建的内存错误检测器）+ LSan 可直接报此类泄漏），
口径同项目 3/5。两版完整输出在 `logs/` 下。

### 第三步：构造/析构中的降级

命令 `./vtable.sh ctor-vcall`：

```text
  Shape 构造中调用 hook → Shape::hook（降级：动态绑定失效）
  Circle 构造中调用 hook → Circle::hook
  ...
  Shape 析构中调用 hook → Shape::hook（降级：动态绑定失效）
```

构造 Shape 层时 vptr 还指向 Shape 的表，虚调用只能解析到 Shape::hook——逐层构造、逐层换表；析构反向同理。纯虚函数可以有函数体（`Shape::name` 类外定义），派生类里 `Shape::name()` 显式复用公共逻辑（`c.name()` 输出两行实证）。

### 第四步：sizeof 布局断言

命令 `./vtable.sh layout`：

```text
sizeof: Empty=1 OneVirtual=8 TwoVirtual=8 FourVirtual=8
sizeof: WithData=16 DerivedFromOne=8 DerivedPlus=16
```

七条 static_assert 在编译期固化：空类 1 字节（保证对象地址唯一）；加虚函数 → 8（一个 vptr）；虚函数 2 个、4 个仍 8（表在类级）；派生类共享基类的 vptr 槽位。

`./vtable.sh all` 依次跑完四步；查看完 `logs/` 后运行 `./vtable.sh clean` 清理。

## How It Works

动态绑定链路的逐行展开（对应 dump 步骤实测）：

```cpp
p->f();
// 编译器生成（伪码）：
// void** vtbl = *(void***)p;      // ① 取对象首 8 字节 = vptr
// void*   slot = vtbl[0];         // ② 按声明顺序查第 0 项
// ((void(*)(void*))slot)(p);      // ③ 间接调用，this = p
```

三个关键事实支撑这套机制。

其一，表在类级：同类型所有对象共享一张 vtable（d1a/d1b 的 vptr 相同），所以虚函数加多少个
都不增大对象，对象只多一个 vptr。

其二，覆盖即改表项：Derived2 覆盖 g，它的表 [1] 项填 `Derived2::g` 地址；Derived1 不覆盖，
[1] 项填的仍是 `Base::g` 地址——"沿用基类实现"不是运行期回退，是表里本来就填着基类地址。

其三，构造/析构逐层换表：进入 `Shape::Shape()` 时 vptr 先被设为 Shape 的表，进入
`Circle::Circle()` 才改指 Circle 的表——构造期虚调用永远解析到"当前正在构造的那一层"。

无虚析构事故的机制一句话：`delete p` 按静态类型 `BaseDtor` 找析构函数，非虚则直接调
`~BaseDtor`——虚表里根本没有派生类析构的入口，`~DerivedDtor` 与它管理的 `extra` 被整体
跳过。

声明 `virtual ~BaseDtor()` 后，析构也成为虚表管理的表项，`delete` 经表查到 `~DerivedDtor`，
析构链由编译器按"派生先析、基类后析"顺序串起来。

## Pitfalls & Q&A

- **现象：打印法在多重继承类上读到的"第一个 vptr"行为怪异**。原因：多重继承对象有多个 vptr 槽位（转成第二个基类指针时用的是另一个槽），首 8 字节只是其中之一。解法：打印法只对单继承可靠；多重继承布局见项目 8。
- **现象：构造函数里调用虚函数"多态失效"，误以为是编译器 bug**。实测：Shape 构造期 hook 输出 Shape 版。原因：vptr 按构造进度逐层换表，基类构造时派生层尚不存在（成员未初始化，调用派生版反而危险）。解法：需要"构造后初始化"语义时用两段式 init() 或工厂函数，不在构造函数里依赖动态绑定。
- **现象：虚析构写了，栈对象和值传递没感觉；一放进容器按基类指针删就漏**。实测：dtor 步骤 derived_dtors=0。原因：虚析构只在"经基类指针 delete"路径生效。解法：基类只要有任何虚函数且会被继承，析构就声明 virtual；不存在经基类删除的类可以不加。

**Q1：vtable 存在哪，什么时候生成？** 编译器为每个含虚函数的类在只读段（macOS 在 __TEXT，见项目 3 的五区模型）生成一份，程序加载时就绪；vptr 在构造函数里由编译器插入的代码赋值——这就是"构造期逐层换表"的物理来源。

**Q2：虚调用比直接调用慢多少？** 多一次内存间接寻址（读 vptr → 读表项 → 调用）加分支预测
压力，现代 CPU 上通常几纳秒级，且内联失效（编译器无法把被调函数体就地展开优化）才是更大
代价。

热路径可用 `final`（编译器可去虚化）或模板/CRTP（Curiously Recurring Template Pattern，
派生类把自身作为模板参数继承基类、把分发挪到编译期完成的手法）静态分发。

先测量再优化。

**Q3：纯虚函数为什么可以有函数体？** 纯虚描述"派生类必须覆盖"，不禁止基类提供公共实现——表项照样生成，只是类成为抽象类不能实例化。典型用途：派生类 override 里先 `Base::f()` 复用公共逻辑再补自己的部分（ctor-vcall 步骤的 `Shape::name` 实证）。
