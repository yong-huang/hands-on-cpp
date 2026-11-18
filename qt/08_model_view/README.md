# 08 · Model/View 正统：可搜索任务清单

> 手写 QAbstractListModel（三角色 + 勾选通知），配 QSortFilterProxyModel 做
> 正则过滤与排序，万行数据不卡视图，并与 QTableWidget 同规模计时对比。
> 完成后你能解释"一条数据怎么走到屏幕"，以及为什么大规模列表要用 Model/View。

## Background

实验 07 的 QTableWidget 在万行规模露出短板：每个格子是一个 QTableWidgetItem
对象，一万行三列就是三万个对象，填充肉眼可见地慢。数据与界面绑死还有一层
代价：同一份数据想同时显示"全部"和"过滤后"，item 控件做不到。

Model/View 是 Qt 的解耦方案：数据住进模型（model，实现标准接口的数据类），
界面是视图（view，只管显示），中间可插代理（proxy，对数据做过滤排序的转换
层）。本实验手写一个任务模型，把万行数据的过滤、排序、勾选全部跑通。

## What

模型视图是一份数据多种呈现的架构。自定义模型继承 QAbstractListModel：
rowCount 报行数，data(索引, 角色) 按角色返回值（role 是视图索取数据的
角度）；写入走 setData 并发 dataChanged（数据变更的通知信号，视图收到才
刷新）。代理插在中间做过滤排序，视图只认代理。

心智模型：可以把模型想成仓库台账，视图是橱窗，代理是橱窗前的筛子——橱窗
永远只展示筛过的货。但和实物橱窗不同的是：筛子一换，橱窗立即换内容，
仓库本体一页没动。

![一次勾选的 Model/View 闭环](images/model_view.svg)

上图怎么读：主路径"万行装载 → 代理 → 视图"；勾选闭环走反向——视图点击经
代理映射回源模型 setData，dataChanged 再把刷新广播回来，六步首尾相接。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/qt/08_model_view/images/model_view.html)
> （或本地打开 [`images/model_view.html`](images/model_view.html)）。

## When to Use

Model/View 适合"数据量大、一份多呈、要过滤排序"的场景：

- 上万行的日志、任务、资产清单（本实验万行实测）
- 同数据多视图：全部列表与"只看未完成"并存，代理各挂一份
- 搜索框实时过滤 + 表头排序的标准界面

几十行的简单列表用 item 控件（实验 07）更快写完；两者规模分界大约在
"列表长到需要滚动才能看全"（几百行往上），到这个量级就换模型。选型对比：

| 方案 | 数据归属 | 什么时候选它 |
|:---|:---|:---|
| item 控件 | 控件自持条目 | 小规模快速出活（实验 07） |
| 自定义模型 + 代理 | 独立数据类 | 万行、多视图、复杂过滤（本实验） |
| 现成 QStandardItemModel | 通用万能模型 | 原型期，角色定制前 |

## Quick Start

前置条件：与实验 01 相同（macOS + brew Qt 6 + cmake）。所有命令在本目录执行。

**第一步：配置并构建**，命令 `./model_view.sh apply`（节选）：

```text
[100%] Built target test_model
  ✅ 生成 build/test_model 与 build/mv_demo
```

**第二步：验收测试 + demo 运行**，命令 `./model_view.sh observe`（节选）：

```text
PASS   : ModelViewTest::filter_and_sort_over_10k()
PASS   : ModelViewTest::setdata_notifies_datachanged()
QDEBUG : ModelViewTest::insert_performance_vs_tablewidget() perf: model=0ms table=6ms (比例 6.0x)
Totals: 5 passed, 0 failed, 0 skipped, 0 blacklisted, 147ms
...
assert: filter visible=111
  ✅ 截图落盘 logs/model_view.png（pixelWidth:=420 pixelHeight:=320 ）
```

三条验收各管一件事：万行正则过滤恰好 100 行且排序首行优先级最大；经代理
勾选后 dataChanged 被测试探针（QSignalSpy：Qt Test 的信号探针，记录信号
与参数）捕获且读回一致；万行装载 0ms 对比 QTableWidget 6ms。目检
`open logs/model_view.png`。

（✅ 自检行只打印在终端不落盘，完整输出在 `logs/test_output.txt`。）

## How It Works

**data 是按角色取值的函数。** 同一个索引，DisplayRole 返回"标题+✓"、
CheckStateRole 返回勾选态、自定义 PriorityRole 返回排序权重。视图要什么
角色就答什么——这就是"一份数据多种呈现"的机制本体，自定义角色用
Qt::UserRole 起号避免冲突。

**写入闭环五步。** 视图勾选 → setData（经代理自动 mapToSource 回源）→
改数据 → emit dataChanged → 视图刷新。测试用 QSignalSpy 探针确认
dataChanged 恰好一次且读回一致——漏发它，症状是"数据变了界面不动"。

**批量插入的钩子。** addTasks 把一万行包在 beginInsertRows/endInsertRows
之间：视图靠这对钩子知道"哪些行正在插入"，只做一次批量重排。裸改容器再
刷新是 item 控件时代的习惯，在模型里等于绕开协议。

**代理的过滤与排序。** setFilterRegularExpression 收一个正则，不匹配的行
对视图隐形（源模型 rowCount 不变）；setSortRole 指定按哪个角色排、sort()
定方向。实测：优先级并列时保持原相对顺序（409 排在 499 前）。

## Pitfalls & Q&A

- **现象：勾选后视图不动、模型里值却变了**。原因：setData 改了数据没发
  dataChanged。解法：每次写完 emit，带上变更的角色列表。
- **现象：断言"排序后首行是 499"失败，实际是 409**。原因：过滤结果里
  最大优先级 9 被十行并列拿走——409/419/…/499（i%10==9 的行）同分，
  稳定排序保持原序取最前的 409。解法：断言排序键本身（首行优先级 == 9），
  不断言并列项的名字。
- **现象：QCOMPARE 里写花括号初始化列表报宏参数太多**。原因：宏把列表内
  逗号当分隔符（实验 06 同款坑）。解法：期望值先赋给具名变量。

**Q1：为什么视图只 setModel(proxy) 而不直接挂源模型？** 代理是过滤与排序
的挂载点；视图认代理，换过滤规则只动代理，模型与视图零改动——这就是
解耦带来的可替换性。

**Q2：rowCount 的 parent 参数什么时候用？** 树形模型的子节点判定用；
列表模型恒返回"parent 无效时才报行数"，写法固定但不可省（协议要求）。

**Q3：roleNames() 是给谁用的？** QML（Qt 的声明式 UI 语言，用于 Qt Quick
界面）与数据组件按角色名取值；纯 Widgets 视图不用它，但写了能让模型在
QML 里直接可用，成本一行。

**Q4：万行 0ms 是不是造假？** addTasks 是一次批量插入（begin/end 包住），
没有逐行事件，0ms 是 Debug 构建的实测；-O2 下同量级。慢的是 QTableWidget
的三万个对象构造——对比的正是两种架构的成本差。
