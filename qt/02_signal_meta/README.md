# 02 · 信号槽与元对象系统：温度换算器

> 用一个 151 行（temperature.h 34 行 + main.cpp 58 行 + test 59 行）的温度
> 换算器拆开 Qt 的对象通信机制：自定义信号与槽、Q_PROPERTY
> 属性系统、按字符串名调用（invokeMethod），再亲手删掉 Q_OBJECT 看编译器如何拦截。
> 完成后你能解释"emit 之后发生了什么"，并用 QSignalSpy 给信号写自动断言。

## Background

两个对象要互相通信，前 Qt 时代的主流写法是回调：持有对方的函数指针，或维护一份
观察者列表逐个通知。这类手写接线有两个反复出现的故障。

一是类型不安全：函数指针签名对不上时，错误在运行期才爆出，甚至静默错调。
二是接线无人管理：对象销毁后回调仍指向旧地址，排查起来全是"偶现"。

Qt 的信号槽为此而生：声明式的接线表 + 编译期签名检查 + 对象销毁自动断线。
支撑这套机制的是元对象系统（moc，Qt 的元对象编译器：扫描标了 Q_OBJECT 宏的
类——Q_OBJECT 是写在类定义首行的 Qt 宏——并生成一份描述信号、槽、属性
的元信息表）。

## What

信号槽是 Qt 的对象间通信机制：控件发出"信号"（如按钮的 clicked），连接到信号
的回调函数即"槽"，随即执行。元对象系统是其地基——每个写了 Q_OBJECT 宏的类
编译期生成一份元信息，供按名调用（invokeMethod）、属性系统（Q_PROPERTY，
"可按名读写、变更即通知"）与信号查询使用。

本实验写一个自定义 QObject 子类，把这套机制逐个按亮。

心智模型：可以把 connect 想象成往一张接线表登记线路——发送者、信号、接收者、
槽四元组。但和人工接线不同的是：登记时编译器就核对签名，接收者析构时线路自动
拆除，emit（在代码里发出信号的写法）之后不需要任何人守在总机旁。

![一次点击的信号槽旅程：从 clicked 到断言](images/signal_meta.svg)

上图怎么读：主路径沿"输入 → clicked → 槽 → emit → QLabel"推进；同一信号同时
被 QSignalSpy 捕获（Qt Test 的"信号探针"，把每次发出的信号连同参数记录进
列表；虚线支路），对应测试侧的三条断言；moc 元信息标记挂在
emit 节点上，表示这一切依赖编译期生成的元信息表。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/qt/02_signal_meta/images/signal_meta.html)
> （或本地打开 [`images/signal_meta.html`](images/signal_meta.html)）。

## When to Use

信号槽适合"多对多、松耦合、跨生命周期"的通知场景：

- UI 事件驱动状态变化：按钮点击 → 模型更新 → 多个视图刷新
- 后台对象向界面投递进度或结果（跨线程通信，QueuedConnection——调用被打包
成事件，投递到接收者线程排队执行）
- 插件式结构：发射方不需要知道有哪些接收者在听

接收双方紧耦合且一对一时，直接成员函数调用更直白；性能敏感的热循环里，
信号槽的排队与遍历开销值得权衡。同类机制对比：

| 机制 | 差异 | 什么时候选它 |
|:---|:---|:---|
| 信号槽 | 签名编译期检查、自动断线、可一对多 | 对象间通知（本实验） |
| std::function 回调 | 更轻，但无自动断线与元信息 | 局部一对一回调 |
| 虚函数覆盖 | 静态继承体系内定制行为 | 框架预留的扩展点 |

## Quick Start

前置条件：macOS + brew Qt 6（Widgets、Test 模块）+ cmake，见实验 01 的前置说明。
所有命令在本目录执行。

**第一步：配置并构建**，命令 `./signal_meta.sh apply`（节选，
完整输出落盘 `logs/build_output.txt`）：

```text
[ 62%] Automatic MOC for target test_temperature
[100%] Built target test_temperature
  ✅ 生成 build/test_temperature 与 build/signal_meta_demo
```

`Automatic MOC` 扫描 temperature.h 的 Q_OBJECT，生成元信息表
（mocs_compilation.cpp），两个可执行文件都链接它。

**第二步：验收测试 + 演示运行**，命令 `./signal_meta.sh observe`：

```text
PASS   : TemperatureTest::initTestCase()
PASS   : TemperatureTest::spy_captures_converted()
PASS   : TemperatureTest::invoke_by_name()
PASS   : TemperatureTest::disconnect_stops_delivery()
PASS   : TemperatureTest::cleanupTestCase()
Totals: 5 passed, 0 failed, 0 skipped, 0 blacklisted, 1ms
...
after click, label = '77 °F'
assert: label ends °F=1, grab 360x160 saved=true
  ✅ 截图落盘 logs/signal_meta.png（pixelWidth:=360 pixelHeight:=160 ）
```

三条断言对应三件事：QSignalSpy 捕获 `converted(77.0)`、invokeMethod 按名调用
成功、disconnect 后计数不再增长。demo 里输入框 25、点击后标签 77 °F，
目检 `open logs/signal_meta.png`。

**第三步：删掉 Q_OBJECT 再构建**，命令 `./signal_meta.sh errors`：

```text
=====> [errors] 复现第一大坑：删掉 temperature.h 里的 Q_OBJECT 宏再构建
  ✅ 编译失败如期发生（退出码 2 ≠ 0），报错落盘 logs/no_qobject.txt
```

报错关键行（节选）：

```text
qobject.h:253:23: error: static assertion failed due to requirement
    'QtPrivate::HasQ_OBJECT_Macro<TemperatureConverter>::Value':
    No Q_OBJECT in the class with the signal
```

拦截发生在编译期：connect 的函数指针重载要求发送者类带 Q_OBJECT 元信息，
缺了它，static_assert 直接点名类名。`./signal_meta.sh all` 依次跑完三步。

## How It Works

**函数指针 connect 在编译期做了什么。** `connect(&t, &T::converted, &c, &C::bump)`
把信号与槽两个成员指针交给模板：签名匹配则生成一段直接调用的转发代码，
不匹配则重载决议失败。Qt 6 推荐它的原因在此——接线错误编译期报出；
Qt4 字符串宏写法则要运行期才发现。

**emit 展开是什么。** emit 是个空宏（纯注释性质），`emit converted(77.0)`
展开后就是"按接线表逐个调用已连接的槽"。同线程默认 DirectConnection：
emit 处同步直呼槽函数；跨线程则转 QueuedConnection（打包成事件跨线程
投递），实验 09 展开。

**invokeMethod 靠什么按名找到函数。** moc 给每个 Q_OBJECT 类生成一张
字符串表（方法名、签名、索引）。`invokeMethod(&t, "celsiusToFahrenheit", ...)`
按名查表、核对签名后转发；属性系统的 `property("celsius")` 走同一份表。

**测试侧的 QSignalSpy。** spy 在 connect 时登记目标信号，emit 时把参数
打包存进内部列表——`spy.at(0).at(0).toDouble()` 就是第一条信号的第一个参数。
它与被测对象完全解耦，适合断言"信号发没发、发了几次、参数是什么"。

## Pitfalls & Q&A

- **现象：`QSignalSpy*` 传给 disconnect 报 `no known conversion ... to
  'const QObject *'`**。原因：Qt 6.12 起 QSignalSpy 只继承
  `QList<QList<QVariant>>`，不再是 QObject 子类。解法：断线测试用普通
  QObject 接收者（本实验的 Counter），spy 只做捕获记录。
- **现象：grep 测试输出 `Totals: 3 passed` 匹配不到，明明三个测试函数全过**。
  原因：QTest 把 initTestCase 与 cleanupTestCase 也计入总数，3 个测试函数
  实报 5 个。解法：按 `0 failed` 判定而非具体数字。
- **现象：`converted` 信号重复 emit 同一值**。原因：setCelsius 未做同值守卫
  时，同值重复设置会反复广播。解法：`qFuzzyCompare` 相同则直接 return
  （temperature.h 已按此实现，观察者少收重复通知）。

**Q1：emit 是关键字吗？** 是空宏，展开后只剩函数调用本身。它的价值是标记
"这里在广播信号"，grep 代码即可定位所有广播点。

**Q2：同一线程里 emit 是同步的吗？** 默认 DirectConnection，是同步直呼：
emit 那一行返回时槽已执行完。需要异步解耦用 Qt::QueuedConnection 显式声明。

**Q3：自定义信号要写实现吗？** 不用。signals: 下的函数体由 moc 生成
（转调 QMetaObject::activate），手写定义反而编译冲突。

**Q4：disconnect 为什么用同一对函数指针？** 连接登记的四元组就是查找键；
用同一对信号槽指针定位线路，编译器同样静态检查签名，避免手写运行期字符串。
