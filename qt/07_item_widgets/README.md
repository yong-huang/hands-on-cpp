# 07 · Item 控件三件套：本地音乐库列表

> 用一个音乐库把三个 item 控件一次配齐：QTableWidget 平铺 50 首曲目、
> QTreeWidget 按艺术家三级分组、QListWidget 收最近播放，外加右键菜单与
> 搜索过滤。完成后你能按"平铺还是分组"选对控件，并用编程触发替代右键点击。

## Background

罗列一批同构数据（联系人、文件、曲目）最直接的做法是堆 QLabel：每行一个
对象，行数一多滚动、选中、右键菜单全都得手写，万行数据直接卡死。

Qt 把这类"一堆条目"的需求做成了 item 控件家族：条目（item）由控件托管，
增删改查、选中状态、右键菜单都是现成的。三个常用成员各管一种组织形态——
表格平铺、树形分组、列表排队。本实验用一个音乐库把三件套同时用上。

## What

item 控件 = 控件自管数据的列表家族。QTableWidget（行×列网格，一格一条）
放曲目明细；QTreeWidget（父子层级）放"艺术家→专辑→曲目"分组；
QListWidget（单列条目）放最近播放。三者共用同一套 item 概念：
每个条目是一个可设置文字、背景、数据的最小单元。

心智模型：可以把三件套想象成图书馆的三种书架——表格是平铺书架（一眼全部）、
树是分类书架（先大类后小类）、列表是还书车（只放最近的）。但和书架不同的是：
条目会自己汇报被选中、被双击，过滤时也只是"藏起来"而非销毁。

![50 首曲目的三种展示：平铺、分组与播放列](images/music.svg)

上图怎么读：主路径"seedLibrary 填充 → QTableWidget 平铺 → 过滤可见 10/50"；
同源数据双写（seedLibrary 同时写进表格与树两处）进 QTreeWidget 分组，
右键 action 与双击进播放列是两条交互出口。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/qt/07_item_widgets/images/music.html)
> （或本地打开 [`images/music.html`](images/music.html)）。

## When to Use

item 控件适合"几十到几千条同构条目"的展示与操作：

- 资产列表：音乐库、下载管理、日志查看器（QTableWidget）
- 层级导航：文件树、分组联系人、课程章节（QTreeWidget）
- 队列展示：最近文件、播放队列、消息列表（QListWidget）

上万条且要复杂排序过滤时，直接上 Model/View（数据与界面分离的架构：模型
管数据、视图管显示，实验 08 的主题）——item 控件把数据与界面绑在一起，
规模一大就吃力。选型对比：

| 控件 | 组织形态 | 什么时候选它 |
|:---|:---|:---|
| QTableWidget | 行列网格 | 多属性明细（本实验曲目表） |
| QTreeWidget | 父子层级 | 天然分组的数据（艺术家→专辑） |
| QListWidget | 单列条目 | 队列/历史（最近播放） |

## Quick Start

前置条件：与实验 01 相同（macOS + brew Qt 6 + cmake）。所有命令在本目录执行。

**第一步：配置并构建**，命令 `./music.sh apply`（节选，
完整输出落盘 `logs/build_output.txt`）：

```text
[100%] Linking CXX executable test_music
[100%] Built target test_music
  ✅ 生成 build/test_music 与 build/music_demo
```

**第二步：验收测试 + demo 运行**，命令 `./music.sh observe`（节选，
完整输出落盘 `logs/test_output.txt` 与 `logs/demo_output.txt`）：

```text
...
PASS   : MusicTest::seed_and_filter()
PASS   : MusicTest::like_action_changes_row()
PASS   : MusicTest::remove_and_recent()
PASS   : MusicTest::tree_expand_collapse()
PASS   : MusicTest::cleanupTestCase()
Totals: 6 passed, 0 failed, 0 skipped, 0 blacklisted, 381ms
...
assert: rows=50 liked=1 shown=10 recent=1 treeTop=5
...
  ✅ 截图落盘 logs/music.png（pixelWidth:=720 pixelHeight:=480 ）
```

（✅ 自检行只打印在终端不落盘；测试完整输出在 `logs/test_output.txt`、demo
在 `logs/demo_output.txt`。）

demo 一次跑完整链路：填充 50 首、首行标记喜欢、过滤出 10 行、树 5 位艺术家
全展开。目检 `open logs/music.png`：左树三级、右表带 ♥ 行、过滤后只剩
Track 3。

## How It Works

**一次数据，两处双写。** seedLibrary 每首歌同时 insertRow 进表格、按
"艺术家→专辑"逐级 findOrCreateChild 建树节点。双写是 item 控件的常态：
三件套各自持有条目副本，没有自动同步——生产里这正是换 Model/View 的理由。

**过滤只藏不删。** applyFilter 对每行 `setRowHidden(!hit)`，rowCount 恒为
50，变的只是可见性。测试用双口径互证：QSignalSpy（Qt 测试工具，把对象发出
的信号连同参数逐次记录）捕获的可见数与逐行 isRowHidden 统计一致，说明
过滤没有误伤数据。

**右键菜单的可测设计。** 菜单里的 QAction（Qt 表示"一个可触发动作"的对象：
菜单项、按钮背后都是它）在构造期创建（常驻成员），真人右键与测试的
`likeAction()->trigger()` 走同一条 triggered 信号路径（信号即 Qt 的对象间
通知机制）。

真正会阻塞的是 `QMenu::exec`——它弹窗等人点击，测试永远只触发 action，
不调 exec。

**树的三级层级。** findOrCreateChild 沿"invisibleRootItem → 艺术家 →
专辑"逐级查找或创建，最后挂曲目叶子。expandAll 后每个层级 isExpanded()
为真，collapseAll 反之——层级状态也是可断言的数据。

## Pitfalls & Q&A

- **现象：rowAt(pos) 编译报错 "no viable conversion from 'const QPoint'"**。
  原因：QTableWidget::rowAt 只吃 Y 坐标（行轴），不像树有 columnAt。
  解法：`rowAt(pos.y())`，列对应用 `columnAt(pos.x())`。
- **现象：测试里调 showContextMenu 直接卡死**。原因：菜单 exec 进模态
  （弹出后停在等待点击）等待；测试又是 offscreen（离屏渲染平台，脚本用
  QT_QPA_PLATFORM=offscreen 启动，无窗口上屏、无真实鼠标）环境。解法：只
  trigger action，exec 的选中逻辑用 selectRow 预演。
- **现象：过滤后rowCount 变成 10，再清空搜索框数据没了**。原因：误用
  removeRow 做"隐藏"。解法：可见性用 setRowHidden，删除才用 removeRow，
  两者语义不同。

**Q1：QTableWidget 和 QTreeView+自定义模型差在哪？** 前者每个格子是
QTableWidgetItem 对象，好写但每条都有对象开销；后者数据与视图分离，
万行更省。本实验 50 行用前者，实验 08 演示后者。

**Q2：为什么右键前要 selectRow？** customContextMenuRequested 只给坐标
不给行；rowAt(pos.y()) 换算后立刻 selectRow，action 全部基于 currentRow
操作——真人右键与编程触发就统一成了一条路径。

**Q3：树和表格的数据会自动同步吗？** 不会。双写是两个独立的条目体系，
改一边另一边不认得。需要自动同步就是 Model/View 的主场（一个模型喂多视图）。

**Q4：50 行会卡吗？一万行呢？** item 控件每行每格都是对象，万行插入明显
变慢（实验 08 有计时对比）；50 行完全无感。量级是选型的第一依据。
