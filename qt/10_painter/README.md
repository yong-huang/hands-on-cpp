# 10 · QPainter 与自定义控件：绘图板

> 手写一个绘图板：QPixmap 双缓冲、鼠标轨迹逐段画线、undo 弹回上一笔、
> 保存 PNG，再用像素级断言证明"线真的画在了该画的地方"。
> 完成后你能解释双缓冲为什么快，并掌握 GUI 自动化测试最硬的一招——像素断言。

## Background

在窗口上画图最直接的想法是"画到哪写到哪"：鼠标事件里直接 QPainter 画上
屏幕。窗口一被遮挡再露出，内容就没了——屏幕内容系统随时可能收回，程序
必须自己保留一份。

这份"正式留存"就是缓冲：所有笔画画进一张离屏 QPixmap（Qt 的位图容器：
一块程序自管的内存画布，可绘制也能整体贴屏），paintEvent 只负责把缓冲
贴上屏幕（实验 01 的 grab() 正是基于同一套后台缓冲机制）。

本实验在自定义 QWidget 里手工复刻这套机制，并用 undo 与保存把它做完整。

## What

双缓冲（double buffering，内容先画进离屏缓冲、再整体贴上屏幕的绘图模式）
是本画布的骨架：鼠标 move 事件把线段增量画进 QPixmap，paintEvent 只做
drawPixmap 一次；undo 弹回最后一笔后全量重放历史。画布是自定义控件的
最小完整体——事件、绘制、状态、持久化四件套俱全。

心智模型：可以把双缓冲想成画室的正式画布——习作草稿（move 事件）随手
记在纸上，每次定稿才落到正式画布；办展（paintEvent）永远只搬正式画布。
但和画室不同的是：正式画布也是程序自己管的内存，resize、保存都从它出发。

![一笔画的旅程：事件流进缓冲，缓冲贴上屏幕](images/painter.svg)

上图怎么读：主路径"按下 → move 轨迹 → 增量画入缓冲 → paintEvent 贴图"；
保存直接从缓冲出图；undo 是缓冲的重放入口，白底重画历史各笔。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/qt/10_painter/images/painter.html)
> （或本地打开 [`images/painter.html`](images/painter.html)）。

## When to Use

双缓冲适合"内容持续累积、需要可回放/可保存"的绘图场景：

- 白板、绘图板、签名板（本实验）
- 图表自绘控件：内容进缓冲，主题切换全量重画
- 需要导出图片的任何自绘界面（缓冲即成品，save 一次完成）

只画几条静态装饰线不需要缓冲（paintEvent 现画即可）；要动画帧率则该看
QOpenGLWidget。自绘手段对比：

| 手段 | 机制 | 什么时候选它 |
|:---|:---|:---|
| 双缓冲 + 增量 | 缓冲常驻，增量追加（本实验） | 交互式绘图 |
| paintEvent 现画 | 每帧重算 | 状态少、重算便宜的图表 |
| QGraphicsScene | 条目化场景管理 | 可拖拽的图形对象群 |

## Quick Start

前置条件：与实验 01 相同（macOS + brew Qt 6 + cmake）。所有命令在本目录执行。

**第一步：配置并构建**，命令 `./painter.sh apply`（节选）：

```text
[100%] Built target test_canvas
  ✅ 生成 build/test_canvas 与 build/painter_demo
```

**第二步：验收测试 + demo 运行**，命令 `./painter.sh observe`（节选）：

```text
PASS   : CanvasTest::stroke_paints_pixels()
PASS   : CanvasTest::save_and_undo_restores()
PASS   : CanvasTest::resize_preserves_content()
PASS   : CanvasTest::cleanupTestCase()
Totals: 5 passed, 0 failed, 0 skipped, 0 blacklisted, 369ms
...
assert: stroke2 visible=1 undoGone=1 kept=1
...
  ✅ 截图落盘 logs/painter.png（pixelWidth:=460 pixelHeight:=360 ）
```

（✅ 自检行只打印在终端不落盘；测试完整输出在 `logs/test_output.txt`、demo
在 `logs/demo_output.txt`。）

三条验收各管一件事：像素级证明"线画在 y=50、线外是白"；保存 PNG 重载
尺寸一致、undo 后第二笔恢复白而第一笔保留；resize 放大后旧线在原位、
新增区域空白。产物 `logs/doodle.png` 与 `logs/painter.png` 可直接目检。

## How It Works

**增量与全量的分工。** move 事件只把一小段线画进缓冲，paintEvent 只
drawPixmap——轨迹几万段也不怕，贴图永远一次整块搬运（blit）。undo 没有增量可撤
（QPixmap 没有"撤一步"操作），走全量重放：白底+重画历史各笔。

**QTest 合成拖拽。** QTest（Qt Test，Qt 自带的测试框架）的
mousePress/mouseMove/mouseRelease 直接派发鼠标事件（实验 04 的事件通路），
画布的 mousePressEvent/moveEvent 原样触发。qWait(50) 等重绘完成再 grab。

**像素断言的三要素。** ① 不开抗锯齿（像素颜色确定可断言）；② 采样点按
几何算（笔宽 4 以线为中心覆盖 y=48~52，采样 y=51 是线内）；③ 正反两个
采样点（线上黑 + 线外白）一起断言，防止"画歪了也算过"。

**resize 的内容迁移。** resizeEvent 里新建目标尺寸白底、把旧缓冲原位
贴回再全量重放——放大后旧内容在原坐标、新增区域是空白。内容随窗口
缩放变形是另一种产品选择，但"不丢"是底线。

## Pitfalls & Q&A

- **现象：demo 断言 kept=0，undo 后第一笔"消失"了**。原因：采样点
  (100,80) 不在对角线上——那条线过 (100,84)。解法：采样点先按几何
  手算再断言（本实验的活教训）。
- **现象：像素断言时灵时不灵**。原因：开了抗锯齿，线边缘是过渡色。
  解法：测试路径固定 QPen 默认（无抗锯齿），或断言"非背景色"而非精确黑。
- **现象：grab 抓到的不是刚画的内容**。原因：paintEvent 还没派发。
  解法：合成事件后 QTest::qWait 让重绘完成。

**Q1：为什么 move 事件不直接 update() 全屏重放？** 可以但没必要：增量
画进缓冲后 update 只触发一次贴图，代价是常数；全量重放每段轨迹一次，
长线会肉眼变卡。增量写、贴图读，各走各的路径。

**Q2：undo 为什么按"一笔"而不是"一段"？** 用户心智的"一步"是抬笔；
按段撤销会撤出半截线。数据结构上 QVector<QVector<QLineF>> 以笔为单位
入栈，正好对齐心智。

**Q3：画布内容怎么跟窗口缩放联动？** 本实验选"原位保留"（新区域空白）；
要内容跟着拉伸，在 resizeEvent 里用 scaled() 复制旧缓冲即可，代价是
位图放大发虚。矢量重放版（保存轨迹重画）才能无限清晰缩放。

**Q4：saveToFile 存的是屏幕还是缓冲？** 缓冲。这正是双缓冲的额外红利：
缓冲就是完整成品图，保存不需要截屏，尺寸也与画布一致。
