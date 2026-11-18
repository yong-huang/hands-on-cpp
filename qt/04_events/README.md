# 04 · 事件系统与事件过滤器：编辑器雏形

> 用一个 114 行（editor_window.h 72 行 + main.cpp 42 行）的编辑器雏形看清
> Qt 事件怎么流动：eventFilter 拦截 Tab 改插
> 四空格、QShortcut 窗口级快捷键、closeEvent 拦下未保存的关闭请求。
> 完成后你能解释一次按键从产生到落定的完整路径，并读懂"事件被吃掉"类 bug。

## Background

控件默认行为不合需求是常态：Tab 键把焦点移出输入框（表单里合理，代码编辑器
里要插缩进）、关闭窗口直接退出（有未保存内容时丢数据）、全局快捷键依赖焦点
位置（切到别的控件就失效）。

子类化每个控件去重写事件函数能解决，但每换一个控件就重写一遍，且"改行为"
和"记录日志"这类横切需求会散落各处。Qt 给了三层不改控件代码的钩子：
过滤器装在事件源上（installEventFilter），快捷键走独立匹配表（QShortcutMap），
关闭确认有专门的 closeEvent。本实验把三层钩子全部按亮。

## What

事件是 Qt 对"发生了什么"的封装（QEvent 子类：KeyPress、Close……），
QApplication::notify 把事件沿"过滤器 → 控件处理函数"派发。eventFilter 是
装在目标对象上的前置关卡：返回 true 吃掉事件，false 放行走默认处理。

心智模型：可以把 eventFilter 想象成大楼门禁——所有访客（事件）先过门禁
（过滤器），门禁登记访客（日志）、可以拦下某人（返回 true）。但和门禁
不同的是：它不巡逻，只看装了它（installEventFilter）的那一个对象。

![一次按键的事件旅程：分发链与两条出口](images/events.svg)

上图怎么读：主路径"事件 → notify → eventFilter → 默认处理/吃掉"；快捷键
（QShortcutMap）在分发链早段旁路匹配，不进控件；出口落到 QTextEdit（Qt 的
多行文本输入控件，即窗口里的编辑框）的四空格与事件日志。

两张结论卡是过滤器判读口径，与 offscreen（QT_QPA_PLATFORM=offscreen，Qt 的
离屏运行模式：不弹真实窗口也能跑界面与事件代码，events.sh 内部已设置）
合成事件约定。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/qt/04_events/images/events.html)
> （或本地打开 [`images/events.html`](images/events.html)）。

## When to Use

事件钩子适合"不改控件源码、只拦特定行为"的场景：

- 编辑器改造：Tab 缩进、回车发送（聊天框）、特定按键拦截
- 窗口级快捷键：Ctrl+S 保存，只要窗口开着，无论焦点在哪个控件
- 关闭守护：脏数据确认（"脏"指已修改未保存，用一个布尔脏标记记录；表单、
文档类应用的标配）

只是响应点击该用信号槽（Qt 的对象间通知机制：控件发出 clicked 信号，预先
连接的接收函数自动被调用）；要处理"信号没覆盖的原始输入"才是事件层。三层机制对比：

| 机制 | 拦截面 | 什么时候选它 |
|:---|:---|:---|
| eventFilter | 单个对象的全部事件 | 改写/记录某控件的事件（本实验） |
| QShortcut | 挂在某窗口上的按键组合 | 窗口级快捷键，不依赖焦点 |
| closeEvent | 关闭请求 | 脏数据确认、退出清理 |

## Quick Start

前置条件：与实验 01 相同（macOS + brew Qt 6 + cmake）。所有命令在本目录执行。

**第一步：配置并构建**，命令 `./events.sh apply`（节选，
完整输出落盘 `logs/build_output.txt`）：

```text
[ 87%] Building CXX object CMakeFiles/test_events.dir/test_events.cpp.o
[100%] Linking CXX executable test_events
  ✅ 生成 build/test_events 与 build/events_demo
```

**第二步：验收测试 + demo 运行**，命令 `./events.sh observe`（节选，完整
输出落盘 `logs/test_output.txt`；耗时每次运行不同）：

```text
...
PASS   : EventsTest::initTestCase()
PASS   : EventsTest::synthetic_events_are_logged_in_order()
PASS   : EventsTest::filter_intercepts_tab()
PASS   : EventsTest::dirty_close_is_intercepted()
Totals: 5 passed, 0 failed, 0 skipped, 0 blacklisted, 269ms
...
assert: tab4spaces=1, saved=1, events=9
  log: KeyPress:16777217        ← Tab 到达过滤器，被改写成四空格
  log: MousePress
  log: KeyPress:16777249        ← Ctrl 本身的按下事件（Q2 的主角）
  log: Shortcut:Ctrl+S          ← 快捷键旁路触发，脏标记清除
  ✅ 截图落盘 logs/events.png（pixelWidth:=420 pixelHeight:=280 ）
```

demo 的事件日志是本实验的教材：hello 五键、Tab（16777217）被过滤器吃掉
改插四空格、Ctrl 按下先于快捷键记录。三条测试分别断言日志顺序、拦截后
焦点仍在、脏数据关闭被拦。目检 `open logs/events.png`。

## How It Works

**过滤器的安装与两问。** `installEventFilter(this)` 之后，发给 m_edit 的
一切事件都先经过 `eventFilter(obj, ev)`。处理时回答两问：obj 是谁、返回
true 还是 false。Tab 分支插入四空格后返回 true——事件到此为止。

**QShortcut 的旁路。** Ctrl+S 不经过编辑框：QShortcutMap 在分发链早段
匹配按键序列，命中即触发 activated 信号。所以测试里焦点在编辑框、
Ctrl+S 照样生效——这正是"保存"类快捷键需要的性质。

**closeEvent 与 ignore。** close() 先发 QCloseEvent：`e->ignore()` 拒绝
关闭（窗口原地不动），`e->accept()` 才真正关。"用户怎么选"做成注入钩子
（`setConfirmHook`）：默认弹真对话框，测试注入固定答案，避开模态 exec 阻塞。

**合成事件的通路。** QTest::keyClicks 把按键事件 sendEvent 直达控件，
不经过窗口系统；installEventFilter 照样拦得到（过滤器在对象派发层，
不在系统层）。这就是 offscreen 下全自动验收事件行为的基础。

## Pitfalls & Q&A

- **现象：过滤器返回 true 后日志有了、文本却没变**。原因：吃掉事件后
  默认处理不执行，但过滤器内自己的改写代码（insertPlainText）要先跑。
  解法：先改写再返回 true，顺序不能反。
- **现象：Ctrl+S 在测试里没触发**。原因：快捷键挂在 window 上，窗口没
  show 时快捷键不激活。解法：测试里先 show + qWait 再发按键。
- **现象：closeEvent 里弹 QMessageBox::question 测试卡死**。原因：模态
  exec 等人工点击，offscreen 下永远等不到。解法：注入确认钩子（本实验
  setConfirmHook 的做法）。

**Q1：eventFilter 和重写 keyPressEvent 怎么选？** 过滤器不改控件类、可
随时装卸、能看事件还没进控件的状态；重写适合"这个控件天生就该这样"的
固有行为。横切日志类需求用过滤器，控件定制用子类重写。

**Q2：日志里 Ctrl+S 前为什么有一条 KeyPress:16777249？** 16777249 是
Ctrl 键本身的按下事件：它先被过滤器记录（修饰键也是事件），随后
QShortcutMap 匹配到组合才触发快捷键。两条记录对应两个层次。

**Q3：accept()/ignore() 和过滤器返回值是一回事吗？** 不是。返回值决定
"事件还往下走不走"；accept/ignore 是事件对象携带的结论标记，closeEvent
用它告诉 Qt 关不关。过滤器返回 false 放行后，处理函数仍可用 ignore 改写结论。

**Q4：怎么确认事件确实被过滤器拦了而不是控件没实现？** 本实验的做法：
过滤器内追加日志 + 断言默认行为未发生（焦点没移走）。两证据齐才算拦截成立。
