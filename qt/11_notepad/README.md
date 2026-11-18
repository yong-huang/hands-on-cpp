# 11 · 🏁 终极串联：完整记事本 Notepad Pro

> 把前十个实验的技能组装成一个完整应用：菜单/工具栏/状态栏、文件全流程
> （新建/打开/保存/另存为）、未保存关闭三选一、查找对话框、最近文件持久化
> ——全部在 offscreen（Qt 的无头运行模式：设 QT_QPA_PLATFORM=offscreen，
> 界面照常创建、测试照常断言，不弹真实窗口）下自动化验收。
> 完成后你拥有第一个功能齐备、一条龙可测的 Qt 应用（距可分发还差打包
> 三件事，见 Q4 与实验 12）。

## Background

会写控件（实验 03）、会管事件（实验 04）、会弹对话框（实验 05）、会存文件
（实验 06），距离"一个能日用的应用"还差最后一层：把这些零件组织进
QMainWindow 的骨架，并让每个用户决定点（关不关、存哪去）都既有真人交互
路径、又有自动化测试路径。

这正是 Qt 应用开发的日常工作形态：交互层写给人用，验收层写给机器跑。
本实验的记事本一次性把两层都建好——三个对话框决策全部做成可注入钩子
（hook：业务代码里留出的替换点，默认走真人对话框，测试时从外面塞进固定
答案），真人路径与测试路径共用同一套业务代码。

## What

QMainWindow 是桌面应用骨架：menuBar（菜单栏）、centralWidget（中央区）、
statusBar（状态栏）、toolbar（工具栏）各司其职。记事本的真身在 QTextEdit。

外围三类服务：文件流程（脏标志——记录"内容改了还没存"的状态位，标题的
● 就是它驱动 + 另存为）、关闭守护（closeEvent 三选一）、持久化（QSettings
存窗口几何——窗口的位置与大小，以及最近文件，实验 06 封装直接复用）。

心智模型：可以把这个记事本想成一个前台 + 档案室的小公司——前台（窗口）
只管交互和状态显示，档案室（QSettings/文件层）只管落盘；两者靠"结论"
（保存/取消）和"路径"传递信息。但和公司不同的是：验收时档案室的行为可以
整体注入替换（钩子），不用真的递单据。

![记事本全场景：从键入到关闭拦截的一条龙](images/notepad.svg)

上图怎么读：主路径六步闭环"键入（脏 ●）→ 查找 → 另存落盘 → 二次置脏 →
closeEvent 拦截 → 注入"保存"写盘"；两张结论卡是钩子注入模式与本实验实测三坑。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/qt/11_notepad/images/notepad.html)
> （或本地打开 [`images/notepad.html`](images/notepad.html)）。

## When to Use

QMainWindow + 钩子化对话框的组合适合一切"多步流程 + 有用户决策点"的
桌面应用：编辑器、管理后台客户端、数据导入导出工具。

单窗体小工具（一个输入框一个按钮）不必上 QMainWindow 骨架；决策点极少
的流程也不需要三选一关闭守护。相关手段对比：

| 手段 | 适合 | 什么时候选它 |
|:---|:---|:---|
| QMainWindow 骨架 | 多菜单多面板应用（本实验） | 功能成型的应用 |
| 单 QWidget 窗口 | 单一功能小工具 | 实验 01-10 的形态 |
| 钩子注入对话框决策 | 任何有确认弹窗的流程 | 需要自动化验收时（本实验核心） |

## Quick Start

前置条件：与实验 01 相同（macOS + brew Qt 6 + cmake）。所有命令在本目录执行。

**第一步：配置并构建**，命令 `./notepad.sh apply`（节选）：

```text
[100%] Built target test_notepad
  ✅ 生成 build/test_notepad 与 build/notepad_demo
```

**第二步：验收测试 + demo 运行**，命令 `./notepad.sh observe`（节选）：

```text
PASS   : NotepadTest::full_flow_roundtrip()
PASS   : NotepadTest::dirty_close_three_choices()
PASS   : NotepadTest::settings_and_recent_restored()
Totals: 5 passed, 0 failed, 0 skipped, 0 blacklisted, 317ms
...
dirty=1 title='● 未命名 - Notepad Pro'
saved=1 dirty=0 title='demo.txt - Notepad Pro'
after close: hidden=1 recentCount=1
  ✅ 截图落盘 logs/notepad.png（pixelWidth:=560 pixelHeight:=400 ）
```

三条验收各管一件事：键入→另存→重开内容逐字一致（含中文）；未保存关闭先
被拦下再选保存放行；重启后几何与最近文件菜单恢复（5 条上限最新在前）。
demo 跑完六步闭环，目检 `open logs/notepad.png`。

## How It Works

**脏标志驱动一切。** QTextDocument::modificationChanged 连到 refreshTitle：
内容一变标题加 ●；保存后 setModified(false) 收口。关闭守护、新建/打开
的确认、标题显示全部读同一个 isDirty()——单一事实来源。

**关闭三选一的落点。** closeEvent 先存几何再判脏：脏则问（真人弹三键框，
测试走注入钩子）。Cancel → ignore() 窗口不动；Save → 成功才 accept；
Discard → 放行。test ② 覆盖 Cancel 与 Save 两条出口，Discard 与 Save
共用放行分支。

**最近文件的复活路径。** 打开/保存成功即 add 进 RecentFiles（实验 06 封装：
去重置顶上限 5）；rebuildRecentMenu 把列表变成可点菜单项，点它等于
openFile(path)——重启后恢复的正是这条链路。

**钩子注入模式。** 三个决策点各配一个 std::function 成员：关闭三选一默认
弹 QMessageBox 真对话框；另存为/打开路径钩子默认为空（返回空即取消，真人
对话框在带窗口环境接入）。测试 setAskSavePath/setCloseChoice 注入固定
答案，业务代码只调钩子不关心答案来源。

## Pitfalls & Q&A

- **现象：程序一启动就 SIGBUS（Bus error 10）**。原因：buildMenus() 在
  m_find 创建之前执行，菜单连接了未初始化的裸指针。解法：先建对象再接线，
  构造顺序即生死（本实验构造器注释里的顺序不可调换）。
- **现象：QTest::keyClicks 喂中文或换行直接 abort**。原因：按键合成走
  ASCII 键码表，多字节字符无法映射。解法：中文内容走 setPlainText 注入，
  再 `document()->setModified(true)` 显式置脏（setPlainText 会重置脏标志）。
- **现象：demo 关窗后定时器全不跑、截图没生成**。原因：默认
  quitOnLastWindowClosed，唯一窗口关闭 = 应用退出。解法：场景类 demo 先
  setQuitOnLastWindowClosed(false)。

**Q1：为什么钩子不做成虚函数？** std::function 是运行时可换的策略：同一次
运行能先注 Cancel 再注 Save（三选一测试正是这么写的）；虚函数要派生子类，
重且不可中途换。

**Q2：菜单里的 qOverload<>(&QDialog::show) 是什么意思？** show 从 QWidget
继承但没有重载，这里只是防御性写法；真正常用它消歧的位置是 QWidget 的
多参槽（如 deleteLater 无参）。语法记法：qOverload<参数列表>(&类::函数)。

**Q3：几何为什么存 QRect 而不是 saveGeometry()？** saveGeometry() 是二进制
QByteArray（含多屏幕状态），恢复要用 restoreGeometry；本实验为 ini 可读、
断言方便存 QRect（QSettings 序列化直接可用）。两种都合规，按验收口径选。

**Q4：这个记事本离"能发布"还差什么？** 功能已齐，差的是出厂三件事：
图标、Release 构建、bundle 自包含（去掉对 brew 路径的依赖）——这正是
实验 12 的全部内容。
