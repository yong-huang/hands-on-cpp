# 06 · 文件 IO 与持久化：编辑器内核

> 一条 QTextStream 走文本（显式 UTF-8），一条 QDataStream 走二进制（版本入档），
> 再用 QSettings 把窗口几何（窗口的位置与大小）与最近文件列表存进 ini
> （一种"键 = 值"的纯文本配置文件格式）。完成后你能给编辑器加上
> "关掉再开，东西还在"的全部持久化能力，并讲清两条流的分工。

## Background

桌面应用重启后"什么都不记得"，根因是数据只在内存里活着。要落地就要写文件，
而写文件的第一道坎是编码：中文内容用默认编码写出去，换台机器读回来就是乱码。

第二道坎是二进制格式的演化：今天写下的数据结构，半年后程序升级了字段，
老文件还读得动吗。第三道坎是配置：窗口位置、最近打开的文件这类"小状态"，
不值得动用文件解析，却需要可靠的读写路径。

Qt 对三类需求各给了一条现成的流：QTextStream（文本，管编码）、QDataStream
（二进制，管版本）、QSettings（键值配置）。本实验把三条路都走一遍往返。

## What

持久化是"内存数据 → 文件 → 读回原样"的往返能力。Qt 对三类需求各给一条流：
QTextStream 管文本（显式 UTF-8）、QDataStream 管二进制（setVersion 版本
档案）、QSettings 管键值配置（IniFormat，测试可隔离到临时目录）。

心智模型：可以把三条流想象成三种打包快递——文本流是"信纸"（收件人要能读），
二进制流是"集装箱"（只认装箱单的版本规则），QSettings 是"前台登记簿"
（查得到就行）。但和快递不同的是：往返必须逐字节还原，任何一侧改了规则
都算事故。

![数据的三条持久化路径：文本、二进制与设置](images/file_io.svg)

上图怎么读：三条泳道各走一条持久化路径，主路径是文本往返（中文字符串 →
显式 UTF-8 落盘 → 读回逐字符比对）；二进制路径多了 setVersion 档案节点；
设置路径终点是去重置顶的最近文件列表。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/qt/06_file_io/images/file_io.html)
> （或本地打开 [`images/file_io.html`](images/file_io.html)）。

## When to Use

三条流各管一类数据，按"谁读"选：

- QTextStream：人要读的文本（文档、日志、导出报告）
- QDataStream：程序自己读回的二进制（缓存、存档、批量结构）
- QSettings：小状态键值（窗口几何、最近文件、偏好开关）

大数据库、需要跨语言共享的格式，用 SQLite 或 JSON 更合适，QDataStream
的格式天生是"本程序专用"。选型对比：

| 手段 | 格式 | 什么时候选它 |
|:---|:---|:---|
| QTextStream | 文本（编码可选） | 人读的文件（本实验主路径） |
| QDataStream | 二进制带版本 | 程序自读自写（实验 09 后台结果用） |
| QSettings | ini（键值对文本）/ 平台原生格式 | 配置键值（最近文件列表） |

## Quick Start

前置条件：与实验 01 相同（macOS + brew Qt 6 + cmake）。所有命令在本目录执行。

**第一步：配置并构建**，命令 `./file_io.sh apply`（节选）。配置阶段的
"Could NOT find WrapVulkanHeaders" 是无害告警（可选图形组件缺失，本实验
用不到）；第二步 demo 输出里的 "qt.qpa.fonts" 字体提示同理，均不影响验收：

```text
[100%] Built target test_file_io
  ✅ 生成 build/test_file_io 与 build/file_io_demo
```

**第二步：验收测试 + demo 运行**，命令 `./file_io.sh observe`（节选）。

```text
...
PASS   : FileIoTest::initTestCase()
PASS   : FileIoTest::text_utf8_roundtrip()
QDEBUG : FileIoTest::binary_roundtrip_and_version() cross-version read of magic: OK（基本类型布局稳定，复杂结构仍需同版本）
PASS   : FileIoTest::binary_roundtrip_and_version()
PASS   : FileIoTest::settings_and_recent_files()
PASS   : FileIoTest::cleanupTestCase()
Totals: 5 passed, 0 failed, 0 skipped, 0 blacklisted, 3ms
...
assert: textOk=1 binOk=1 recent=/x.txt,/y.txt
...
  ✅ 截图落盘 logs/file_io.png（pixelWidth:=420 pixelHeight:=260 ）
```

（✅ 自检行只打印在终端不落盘；测试完整输出在 `logs/test_output.txt`、demo
在 `logs/demo_output.txt`。）

三条验收对应三件事：中文多行文本逐字符往返、二进制字段还原、QSettings 几何
往返加最近文件去重置顶。产物教材 `logs/demo_note.txt` 可直接查看 UTF-8 中文；
`recent=/x.txt,/y.txt` 显示重复添加的 x.txt 被置顶且只留一条。

## How It Works

**文本流为什么必须显式 UTF-8。** QTextStream 不设编码时用运行环境的本地
编码，同一文件换个 locale 读回来就是乱码。`setEncoding(Utf8)` 把规则钉死
在写读两侧，`demo_note.txt` 的中文与 ✓ 才能逐字符还原。

**二进制的版本档案。** `setVersion(QDataStream::Qt_6_0)` 固化字段编码规则。
实验做了跨版本对照：写出方 Qt_6_0、读取方降到 Qt_5_15，头部 int 实测仍读得
对（基本类型布局稳定）；但复杂容器一旦布局漂移就会读错——生产代码两端必须
同一版本号，这是硬纪律。

**QSettings 与测试隔离。** `QSettings(path, IniFormat)` 把键值写到指定 ini，
测试传 QTemporaryDir 路径，不碰用户真实配置。几何存 QRect，读回 toRect()
即得——常用类型装进 QVariant（Qt 的通用值容器），QSettings 自带序列化。

**最近文件的三行逻辑。** 去重（removeAll）、置顶（prepend）、截断（超过
5 条 removeLast）。顺序不能换：先去重才不会自己挤掉自己，最后才截断。

## Pitfalls & Q&A

- **现象：QCOMPARE 里写花括号初始化列表报 "too many arguments to
  function-like macro"**。原因：QCOMPARE 是宏，列表里的逗号被当成参数
  分隔符。解法：先把期望值赋给具名变量再比较（本实验 expected 的做法）。
- **现象：中文写出去是乱码或问号**。原因：QTextStream 没设编码，走了
  本地默认。解法：写读两侧都 `setEncoding(QStringConverter::Utf8)`。
- **现象：跨版本读二进制，字段错位**。原因：setVersion 两侧不一致，复杂
  结构布局漂移。解法：版本号写进文件头做校验，两端同一 setVersion。

**Q1：QIODevice::Text 标志管什么？** 写出时把 `\n` 转成平台换行（Windows
的 `\r\n`），读入时转回来。要逐字节稳定就用默认二进制模式，别加 Text。

**Q2：QSettings 存 QRect 靠什么？** QSettings 内置常用 QVariant 类型的
序列化，ini 里展开成逗号分隔字段；自定义类型才需要自己转字符串。

**Q3：为什么最近文件上限定 5 条？** 数量本身随意；价值在"截断逻辑要跟着
去重一起测"——先 add 满上限再重复添加，才能同时验证置顶与挤尾。

**Q4：临时目录测试后需要清理吗？** QTemporaryDir 对象析构时自动删除整个
目录，测试不必手工清场；这正是它比固定路径适合测试的原因。
