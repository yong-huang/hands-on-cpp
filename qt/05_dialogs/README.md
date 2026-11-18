# 05 · 对话框全家桶与自定义 QDialog：查找对话框

> 手写一个自定义查找对话框（信号回传数据、双按钮双路径），再把颜色对话框
> 走通"零人工点击"的编程化验收路径。完成后你能区分模态与非模态的正确用法，
> 并知道为什么标准对话框的静态方法在自动化测试里是禁区。

## Background

弹窗让用户做一次选择，实现起来却常出两类事故。一类是数据回传走歪：父窗口
直接扒弹窗内部控件的读数，弹窗成了父类的附属品，换个地方就没法复用。
另一类是自动化测试卡死：测试环境没有真人点击，弹窗弹出来就永远等在那里。

QDialog（Qt 的对话框基类：独立小窗口，一次交互后关闭）给了一套现成的
路径约定——accept/reject 两条出口、result 结论值、以及"数据随信号回传"
的惯用法。本实验自定义一个查找对话框，并用编程化点击走通两条路径。

## What

对话框是一次性交互窗口。模态（modal，exec() 弹出并阻塞到关闭为止）适合
强制选择；非模态（show() 弹出，主窗口仍可交互）适合查找这类边看边改的场景。

自定义对话框继承 QDialog（Qt 的对话框基类），用 QDialogButtonBox（标准
按钮排布控件）提供两条出口：查找 → accept()（结论=Accepted），取消 →
reject()（结论=Rejected）。

父窗口读 result() 拿结论、收信号拿数据——信号即 Qt 的对象间通知机制，
对象发出，连接好的接收函数随即执行。

心智模型：可以把 accept/reject 想象成投票箱的两个投递口——任何入口都只能
投出"已接受"或"已拒绝"两种结论，父窗口开箱验票（result()）。但和投票
不同的是：数据不进箱，走旁边的信号专线直送父窗口。

![对话框的打开方式：自定义双路径与标准对话框口径](images/dialogs.svg)

上图怎么读：主路径"注入查找词 → 点击查找 → 信号回传 → accept 关闭 →
父窗高亮"；下方支路是颜色对话框的实例化路径，静态方法被标为 offscreen 禁用（offscreen：
Qt 的无头运行平台插件 QT_QPA_PLATFORM=offscreen，无真实窗口系统、无人点击，
专供自动化验收）。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/qt/05_dialogs/images/dialogs.html)
> （或本地打开 [`images/dialogs.html`](images/dialogs.html)）。

## When to Use

自定义 QDialog 适合标准对话框覆盖不了的交互：

- 带业务语义的表单弹窗：查找并高亮、批量重命名、连接向导
- 需要"边看主窗口边操作"的辅助面板（非模态）
- 结论与数据都要规范回传的任何一次性交互

纯"选文件/选颜色/选字体/问一句"直接用 QFileDialog、QColorDialog、
QFontDialog、QInputDialog、QMessageBox 五件套，不必自制。选型对比：

| 方式 | 差异 | 什么时候选它 |
|:---|:---|:---|
| 五大标准对话框 | 开箱即用，样式随平台 | 通用选择类交互 |
| 自定义 QDialog | 结论与数据信号自行定义 | 业务弹窗（本实验） |
| QMainWindow 弹出新窗 | 生命周期独立，无结论约定 | 长驻工具面板 |

## Quick Start

前置条件：与实验 01 相同（macOS + brew Qt 6 + cmake）。所有命令在本目录执行。

**第一步：配置并构建**，命令 `./dialogs.sh apply`（节选，
完整输出落盘 `logs/build_output.txt`）：

```text
-- Configuring done (0.2s)
...
[100%] Built target test_dialogs
  ✅ 生成 build/test_dialogs 与 build/dialogs_demo
```

**第二步：验收测试 + demo 运行**，命令 `./dialogs.sh observe`（节选，
完整输出落盘 `logs/test_output.txt` 与 `logs/demo_output.txt`）：

```text
...
PASS   : DialogsTest::find_dialog_two_paths()
PASS   : DialogsTest::signal_carries_both_args()
PASS   : DialogsTest::color_dialog_programmatic()
PASS   : DialogsTest::modeless_keeps_parent_responsive()
PASS   : DialogsTest::cleanupTestCase()
Totals: 6 passed, 0 failed, 0 skipped, 0 blacklisted, 304ms
...
after find: query='needle' found=1, dialog hidden=true
picked color: #0066cc
...
  ✅ 截图落盘 logs/dialogs.png（pixelWidth:=420 pixelHeight:=280 ）
```

（✅ 自检行只打印在终端不落盘；测试完整输出在 `logs/test_output.txt`、demo
在 `logs/demo_output.txt`；耗时每次运行不同。）

四条测试各管一件事：accept/reject 双路径、信号参数完整、颜色对话框编程化、
非模态打开时主窗口仍可响应。demo 全程无人点击：编程注入"needle"、点查找、
正文命中高亮，目检 `open logs/dialogs.png` 可见 needle 处于选中态。

## How It Works

**两条出口怎么接。** QDialogButtonBox 的 accepted 接一段 lambda：先
`emit findRequested(text, cs)` 发数据，再 `accept()` 关闭并写结论；rejected
接 `reject()`。父窗口读 result() 拿结论、收信号拿数据。

**编程化点击替代真人。** `dlg->okButton()->click()` 与真人点击同信号路径
（clicked），accepted → emit → accept 全链照常走。配合 QSignalSpy（Qt Test
的信号探针，记录信号与参数）断言参数与结论，全程零人工输入。

**颜色对话框的实例化路径。** 静态方法 `getColor()` 内部 exec——offscreen
下等不到点击必然挂死。等价做法是实例化：`setCurrentColor` 预选、`accept()`
结束、`selectedColor()` 读回断言。菜单另外四个标准入口只登记不弹出。

**非模态与主窗口共存。** 查找对话框 show() 后，主窗口的槽（连接到信号、
被触发即执行的接收函数）仍能被编程触发并立即完成（modeless_keeps_parent_responsive 的探针断言）；换成 exec() 则
主窗口事件暂停，这正是"查找要边看边改"必须非模态的原因。

## Pitfalls & Q&A

- **现象：测试弹标准对话框后整个进程挂住**。原因：静态方法（getColor/
  getText）内部 exec，offscreen 下等不到人工点击。解法：一律实例化 +
  编程 accept（pickColorProgrammatically 的做法）。
- **现象：父窗口读弹窗数据要扒控件指针，换场景就废**。原因：数据没走信号，
  弹窗与父窗口耦合死。解法：数据随 findRequested 信号回传，弹窗可独立复用。
- **现象：accept() 后 result() 读到旧值**。原因：result 在 accept/reject
  内部写入，之前读的是默认 0。解法：先点击按钮再读结论，顺序与真人一致。

**Q1：emit 之后再 accept()，顺序能反吗？** 不能倒过来。accept() 只是隐藏
窗口并写入结论，并不销毁对象（栈上对象出作用域才析构）；但调用方拿到结论后
通常随即销毁对话框，先 emit 后 accept 保证接收方处理时弹窗仍有效。

**Q2：exec 和 show 的本质差别？** exec 起一个内层事件循环（不断取事件并
派发处理的循环）并阻塞调用处，返回值即结论；show 只是请求显示、立刻返回。测试与自动化场景优先 show。

**Q3：QDialogButtonBox 比手排两个 QPushButton 好在哪？** 按钮顺序自动随
平台约定（macOS 取消在左、Windows 在右），且 accepted/rejected 信号现成；
手排按钮要自己连 accept/reject 并处理平台差异。

**Q4：非模态对话框怎么持久化数据给父窗口？** 同一条 findRequested 信号
即可——非模态只是不阻塞，回传机制与模态完全一致；需要多次回传就多 emit。
