# 03 · 布局系统与常用控件：联系人表单

> 用一个联系人表单串起 QFormLayout、输入校验器与信号驱动的状态联动：
> 必填项填齐按钮才亮、spin 与 slider 互为镜像、窗口放大布局自动重排。
> 完成后你能用布局器搭出表单，并解释"abc 为什么不算非法输入"。

## Background

实验 01 的按钮坐标是手写的：`btn->setGeometry(160, 130, 160, 60)`。
窗口一放大，按钮还钉在原坐标，四周留出大片空白；控件再多几个，
每个都要手算像素，窗口缩放后的重叠与错位无法避免。

布局系统（layout，管理子控件尺寸与位置的 Qt 对象）接走了这件事：
控件交给布局器排列，窗口变化时它按规则重排全部子控件。

本实验用表单专用的 QFormLayout 搭一个联系人表单，并让"必填填齐才可提交"
成为信号驱动的自动行为（信号是控件状态变化时 Qt 发出的通知，接到通知被
调用的函数叫槽）。

## What

布局器是挂在窗口上的排班员：addRow 登记的控件由它统一安排几何位置，
窗口 resize 时自动重排。QFormLayout 是布局家族里专管表单的成员——
每行"标签 + 字段"两列对齐，天然适合注册表、设置页。

心智模型：可以把布局器想象成教室排座位——你只说"这行是姓名、这行是年龄"，
桌椅怎么摆、窗户(窗口)变大后怎么重新散开，排班员负责。但和人工排座不同的是：
它每帧都重算，控件增删、文字变长、窗口缩放都会触发重排，不存在"排完就不管"。

![表单联动链：一次键入如何点亮提交按钮](images/layout_form.svg)

上图怎么读：主路径沿"输入必填字段 → textChanged 信号 → updateSubmit 槽 →
按钮 enabled"推进，提交后 resize 到 800x600 截图验收；两张结论卡分别是
校验器（validator，逐字符审查输入的对象）三态语义与越界检查口径。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/qt/03_layout_form/images/layout_form.html)
> （或本地打开 [`images/layout_form.html`](images/layout_form.html)）。

## When to Use

布局器适合"控件集合随窗口缩放、随内容增删"的常规界面：

- 设置页、注册表单（QFormLayout 的主场）
- 工具栏 + 主视图 + 状态栏的骨架（QVBoxLayout）
- 按钮矩阵、棋盘类排布（QGridLayout）

固定像素的启动画面、全屏绘图区（画布自己就是布局主角）不需要布局器。
常见布局选型：

| 布局 | 形态 | 什么时候选它 |
|:---|:---|:---|
| QFormLayout | 标签-字段两列表单 | 设置页、注册页（本实验） |
| QVBoxLayout / QHBoxLayout | 纵向 / 横向堆叠 | 工具栏、按钮列 |
| QGridLayout | 行列网格 | 计算器按键、缩略图墙 |
| setGeometry 手工坐标 | 写死像素 | 固定画布的特殊界面（实验 01 演示过） |

## Quick Start

前置条件：与实验 01 相同（macOS + brew Qt 6 + cmake）。所有命令在本目录执行。

**第一步：配置并构建**，命令 `./layout_form.sh apply`（节选，
完整输出落盘 `logs/build_output.txt`）：

```text
[ 62%] Automatic MOC for target test_form
[100%] Built target test_form
  ✅ 生成 build/test_form 与 build/form_demo
```

**第二步：验收测试 + demo 运行**，命令 `./layout_form.sh observe`（节选；
耗时每次运行不同）：

```text
PASS   : FormTest::validator_three_states()
PASS   : FormTest::required_fields_drive_submit()
PASS   : FormTest::spin_slider_mirror()
PASS   : FormTest::resize_keeps_children_inside()
Totals: 6 passed, 0 failed, 0 skipped, 0 blacklisted, 272ms
...
assert: title=submitted, grab 800x600 saved=true
  ✅ 截图落盘 logs/layout_form.png（pixelWidth:=800 pixelHeight:=600 ）
```

四个测试各管一件事：校验器三态、必填联动提交按钮、spin（QSpinBox 数字
微调框）与 slider（QSlider 滑条）双向镜像、两种窗口尺寸下子控件不越界。

demo 程序化填表后标题变 `submitted`，放大到 800x600 再截图——目检
`open logs/layout_form.png` 表单铺满窗口。

## How It Works

**validator 的三态语义。** 校验器（validator，逐字符审查输入的对象）每次
编辑返回三态：Invalid（再补也不合法）、Intermediate（暂不合法可继续输入）、
Acceptable（已合法）。实测：`"abc"` 是 Intermediate——没有 @ 但还能补全。

**信号驱动联动。** 提交按钮的可用性不是轮询出来的：两个必填框的
`textChanged` 信号都接到 `updateSubmit` 槽，键入或删除立即重算
`setEnabled`。spin 与 slider 的互镜像同理——两个 valueChanged
信号互接对方的 setValue。

**QFormLayout 的行登记。** `addRow("姓名*", m_name)` 一行完成"左标签 +
右字段"的登记与对齐；行数不限，窗口变矮时布局器压缩各行高度而不挤坏控件。

**resize 重排时机。** resize 事件进队列 → 布局器激活重算 → 各控件
setGeometry。测试在 resize 后 `qWait(60)` 就是在等这条链派发完——
不等就断言，读到的还是旧几何。

## Pitfalls & Q&A

- **现象：把 "abc" 断言成 Invalid 失败，实际是 Intermediate**。原因：
  三态里 Intermediate 表示"可补全"，只对"永远不可能合法"的输入判 Invalid。
  解法：测试按三态分别构造用例（本实验 validator_three_states 的口径）。
- **现象：程序化 `setText("坏格式")` 后提交仍可用，校验器没拦住**。原因：
  validator 只审查键盘输入路径，setText 直设文本不经过它。解法：提交槽里
  再用 `validate()` 或 `hasAcceptableInput()` 复核一次。
- **现象：resize 后立刻断言子控件几何，读到旧值**。原因：重排是事件驱动的，
  断言跑在派发之前。解法：`QTest::qWait` 留出派发时间再读。

**Q1：为什么 spin 和 slider 能互为镜像而不会死循环？** setValue 相同值时
不发射 valueChanged（"发射"即信号被发出，同值静默），镜像链自然收敛；
这是 Qt "值不变不发"约定的直接性质。

**Q2：必填校验为什么不用 validator 做？** validator 管"单字段格式"，
必填是"跨字段组合状态"，交给槽统一计算 setEnabled 更直接；两者分层使用。

**Q3：QFormLayout 和两列 QGridLayout 什么关系？** 表单场景下 QFormLayout
等价于自带对齐策略的两列网格，还附带 platform 样式适配；纯表格数据再用
QGridLayout。

**Q4：布局嵌套有上限吗？** 没有——布局器可以套布局器（addRow 里放子
QVBoxLayout 即可），复杂界面都是"骨架布局 + 局部布局"的组合，本实验
只用了一层。
