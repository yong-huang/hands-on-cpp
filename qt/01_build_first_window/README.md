# 01 · 构建体系与第一个窗口：从 CMakeLists 到离屏截图

> 把 Qt 工程的构建搬进手写 CMake：用 find_package 声明依赖、用一行链接接入
> Qt6::Widgets，再让程序在无显示器的终端里跑通事件循环并截图验收。
> 完成后你能独立配置 Qt6 工程、指认漏链接类报错的机理，让 GUI 程序进入全自动验收。

## Background

从模板新建 Qt 工程，最常见的做法是在 Qt Creator 里点"新建项目"：向导生成
构建文件，按钮一按就出窗口。黑盒的代价在两个时刻出现。

第一个时刻是撞上链接报错：链接（linking，把机器码与用到的库装配成最终
可执行文件的那一步）出错时报 `Undefined symbols`——没有行号，不知道
是哪一行配置出了问题。

第二个时刻是自动化验收：想让"界面能跑起来"进脚本、进 CI
（Continuous Integration，持续集成——代码提交后自动构建与测试的
服务器流程），而脚本环境没有显示器，程序起不来。

Qt 6 起，官方把 CMake（跨平台构建系统，读一份声明文件、生成对应平台的
构建工程）定为推荐构建系统，qmake 转入维护模式。本实验手写 CMake 从零
配出第一个窗口程序，并让它在无头（headless，无显示器的运行环境）模式跑通。

## What

本实验的产物是一套最小"构建-运行-验收"体系：CMakeLists.txt 声明依赖，
cmake 按声明找到 Qt，clang 编译链接出可执行文件；程序再在 offscreen 平台
（Qt 的软件渲染插件，用内存像素替代真实窗口系统）运行，把窗口像素写成 PNG。

可以把 `Qt6::Widgets` 想象成一张"三合一"会员卡：头文件路径（编译期用）、
链接库（链接期用）、宏定义，一起随链接行传入工程。但与 include path 不同：
它是 imported target（封装依赖信息的导入目标），删掉链接行、只留头文件
路径，编译照样过，链接必然报错。

![Qt 构建与离屏运行管线：从 CMakeLists 到截图](images/build_first_window.svg)

上图怎么读：主路径沿"声明 → 配置 → 编译 → 链接 → 无头启动 → 截图"从左到右
推进；链接器节点的"漏链接即报错"对应 Quick Start 第三步实验。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/qt/01_build_first_window/images/build_first_window.html)
> （或本地打开 [`images/build_first_window.html`](images/build_first_window.html)）。

## When to Use

手写 Qt 构建配置在三件事发生时最有价值：

- 撞上 `Undefined symbols`、`file not found` 这类报错，需要判断依赖声明哪一环缺失
- 要让界面程序进脚本或 CI 自动验收，环境没有显示器
- 工程要跨平台分发，需要一份不绑定 IDE 的构建声明

单文件原型不用配 CMake：`clang++ main.cpp` 编完即得。常见构建方式对比：

| 构建方式 | 差异 | 什么时候选它 |
|:---|:---|:---|
| Qt Creator 向导 | 全自动生成配置，细节不可见 | 日常快速起项目 |
| 手写 CMake | 依赖声明显式可见，命令行可复现 | 学习期、CI、跨平台工程（本实验） |
| qmake `.pro` | Qt5 时代主力，Qt6 起维护模式 | 维护存量工程 |

## Quick Start

前置条件：macOS（本实验在 Apple Silicon 上实测；brew、sips、open 均为
macOS 专属）。依赖用 brew（Homebrew，macOS 的包管理器；未安装先按
brew.sh 安装）装齐：`brew install qt cmake`。所有命令在本目录执行。

**第一步：配置并构建**，命令 `./build_first_window.sh apply`
（节选，完整输出落盘 `logs/build_output.txt`）：

```text
-- Configuring done (0.8s)
...
[ 25%] Automatic MOC for target first_window
[100%] Linking CXX executable first_window
[100%] Built target first_window
  ✅ 生成 build/first_window（完整输出落盘 logs/build_output.txt）
```

`Automatic MOC` 一行来自 AUTOMOC。moc（Qt 的元对象编译器）为信号槽生成
辅助代码——信号槽（Qt 的对象间通信机制：控件发出"信号"，如按钮的 clicked；
连接到信号的回调函数即"槽"，随即执行）。

**第二步：无头运行与截图**，命令 `./build_first_window.sh observe`
（节选，程序输出落盘 `logs/run_output.txt`）：

```text
=====> [observe] offscreen 无头运行：程序化点击改标题 → grab 截图 → 断言，失败即非零退出
qt.qpa.fonts: Populating font family aliases took 60 ms. ...
assert title: 'clicked 1 times' -> PASS
assert grab: 480x320 saved=true
  ✅ 截图落盘 logs/first_window.png（pixelWidth:=480 pixelHeight:=320 ）
```

首行字体警告是 offscreen 首跑的预期行为（软件渲染环境没有系统字体映射
表），不影响断言与截图。程序 500ms 代码触发点击、1200ms 断言并截图，
全程无人工交互、退出码 0；目检 `open logs/first_window.png` 应见一枚按钮。

**第三步：制造链接错误**，命令 `./build_first_window.sh errors`（节选）：

```text
=====> [errors] 复现链接错误：把 Qt6::Widgets 链接行换成只保留 include 路径的版本（编译能过、链接爆）
  ✅ 链接失败如期发生（退出码 2 ≠ 0），报错原文落盘 logs/link_error.txt
```

报错原文（节选）：

```text
Undefined symbols for architecture arm64:
  "QApplication::exec()", referenced from:
      _main in main.cpp.o
  "QApplication::QApplication(int&, char**, int)", referenced from:
      _main in main.cpp.o
  "QApplication::~QApplication()", referenced from:
      _main in main.cpp.o
```

脚本把链接行换成只有头文件路径的版本再构建：编译期零报错，链接期报出
exec、构造、析构三张"欠条"——可以把 undefined symbol 想象成链接器记下的
欠条（某个符号还没人提供定义）；但和真实欠条不同的是：它不会过期，
一张没兑现，链接就必定失败。

完整报错里还有几十张同类欠条（41 处 `referenced from`），全部指向同一个
原因。`./build_first_window.sh all` 依次跑完三步；看完产物再 `clean` 清理。

## How It Works

**find_package 与 keg-only。** brew 安装的 Qt 是 keg-only（Homebrew 不把
该包放进全局路径的安装策略），编译器默认搜不到它。

`cmake -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"` 把 cmake 指到 Qt 安装
前缀，find_package 才能读到 `lib/cmake/Qt6/Qt6Config.cmake` 入口文件；
`Found WrapOpenGL` 等行即这次查找的副产物。

**imported target 的三合一职责。** `target_link_libraries` 一次传入三样：
头文件搜索路径、框架链接指令、宏定义。第三步只摘走"库链接"这一样，
编译期无察觉、链接期才爆欠条——机理与符号表实验（core/01）相同。

**事件循环与程序化点击。** `app.exec()` 是事件循环（不断取事件、派发信号
的循环），程序在此阻塞直到退出。`QTimer::singleShot(500, ...)` 向循环投递
定时事件；`btn->click()` 直接派发 clicked 信号——offscreen 验收自动化的关键。

**offscreen 与 grab。** offscreen 平台插件替代 Cocoa（macOS 自带的原生窗口
与图形框架）完成窗口管理与像素合成，窗口画在内存缓冲里；`QWidget::grab()`
把这份缓冲读成 QImage，不依赖真实显示器。

## Pitfalls & Q&A

- **现象：裸敲 `qmake --version` 报 Qt 5.15.2**。原因：本机 anaconda 自带的
  旧 qmake 在 PATH 更靠前位置。解法：Qt6 工程一律走 CMake +
  CMAKE_PREFIX_PATH，不碰命令行 qmake。
- **现象：find_package 报 `Could not find a package configuration file "Qt6"`**。
  原因：漏了 CMAKE_PREFIX_PATH。解法：构建命令带上
  `-DCMAKE_PREFIX_PATH="$(brew --prefix qt)"`。
- **现象：摘依赖实验报 `'QApplication' file not found` 而非 undefined
  symbols**。原因：include 路径与链接库一起被摘，编译期就断在头文件。
  解法：只摘链接（换成 `target_include_directories`）。

**Q1：本项目没写 Q_OBJECT 宏，信号槽照样工作，为什么？** Q_OBJECT 只在
自定义 QObject 子类时必需（moc 为它生成元信息）；本工程 connect 用函数
指针重载，编译器静态检查签名即可。项目 2 出现自定义信号时才会遇到
Q_OBJECT 缺失的经典报错。

**Q2：`grab()` 为什么在 offscreen 下也能拿到像素？** grab 读的是 Qt 维护的
窗口后备缓冲（backing store），offscreen 平台把它渲染在内存里；真实显示器
只影响"谁把缓冲搬上屏幕"。

**Q3：`btn->click()` 与真实鼠标点击等价吗？** 信号派发层面等价（同一条
clicked 信号），但真实点击还牵涉窗口系统的事件捕获与命中测试，差异在
项目 4（事件系统）展开。

**Q4：定时器为什么用 `QTimer::singleShot` 而不用 `sleep`？** sleep 阻塞
主线程，事件循环停摆，信号与重绘全部派发不出去；singleShot 本身是投递
进循环的事件，天然适合验收脚本。
