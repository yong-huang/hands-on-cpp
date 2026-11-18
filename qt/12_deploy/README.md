# 12 · 🏄 出厂发布：macdeployqt 打包与分发

> 把实验 11 的记事本变成"拷给谁都能双击运行"的自包含 .app：Release 构建、
> macdeployqt 拷入 12 个 Qt 框架并修 rpath，再用三条脚本断言证明 bundle
> 不再依赖任何 brew 路径。完成后你掌握 Qt 应用出厂前的最后一公里。

## Background

实验 11 产出的记事本在自己机器上跑得欢，拷给同事就是打不开：二进制里的
Qt 函数在请求 `/opt/homebrew/opt/qt/...` 路径的框架——那是你机器上 brew
装 Qt 的位置，别人机器上没有。

打平这最后一公里要三件事：Release 构建（调试断言与符号表不再拖累发布物）、
macdeployqt（把依赖的 Qt 框架拷进 .app 内部并改写查找路径）、验收脚本
（证明"自含"不是感觉而是事实）。本实验把三件事串成一条命令，并让每件事
都有可执行断言。

## What

.app 是一个目录（bundle），`Contents/MacOS` 放二进制、`Contents/Frameworks`
放依赖框架、`Info.plist` 声明入口。macdeployqt 读二进制的依赖表，把 Qt
框架拷进 Frameworks 并把引用改写为 @rpath（bundle 内相对路径找库）。

心智模型：可以把部署器想成搬家公司——你的程序（主二进制）原来把家具清单
指向各个工厂（brew 路径），搬家后清单全部改写成"我家库房第 N 架"。但和
搬家不同的是：清单改写必须零遗漏，一条 /opt/homebrew 残留就等于搬家失败。

![出厂三部曲：Release 构建、框架自含、原生启动](images/deploy.svg)

上图怎么读：主路径六步"Release 构建 → 未部署 .app（引用 4 处）→
macdeployqt → 自含 .app（12 框架）→ otool 断言 → 原生启动"；断言口径见
下方两张结论卡。

> 🌐 **交互版**：[在线打开（GitHub Pages）](https://hyhit.github.io/hands-on-cpp/qt/12_deploy/images/deploy.html)
> （或本地打开 [`images/deploy.html`](images/deploy.html)）。

## When to Use

打包发布是 Qt 桌面应用交付前的必备工序：

- 交付成品给无开发环境的同事或客户
- 把作品挂到仓库 release 页供下载
- CI 上自动产出可下载的 nightly 包

自己机器上迭代开发不需要每次部署（brew Qt 直连更快）。三大平台工具对照：

| 工具 | 平台 | 什么时候选它 |
|:---|:---|:---|
| macdeployqt | macOS .app（本实验） | mac 交付 |
| windeployqt | Windows exe | win 交付 |
| linuxdeployqt | Linux AppImage | linux 交付 |

## Quick Start

前置条件：实验 11 的源码（已复制进本目录）、brew Qt 6、cmake。所有命令在
本目录执行。

**第一步：Release 构建出壳**，命令 `./deploy.sh apply`（节选）：

```text
[100%] Linking CXX executable NotepadPro.app/Contents/MacOS/NotepadPro
  ✅ 生成 build/NotepadPro.app（未部署态）
  ✅ 部署前 brew 引用数：4（落盘 logs/brew_refs_before.txt）
```

MACOSX_BUNDLE 让 CMake 产出标准 .app 目录；4 处 brew 引用就是待消除的
依赖痕迹（otool -L 可见，数量落盘留作前后对照）。

**第二步：部署 + 三条断言**，命令 `./deploy.sh all`（节选）：

```text
=====> [check-1] otool -L 主二进制：零 /opt/homebrew 引用（全部指向 bundle 内 @executable_path）
  ✅ otool -L 无 /opt/homebrew 引用
=====> [check-2] bundle 自含：Frameworks 目录有 Qt 框架，Info.plist 有可执行声明
  ✅ QtWidgets/QtGui/QtCore 框架在列，Info.plist 含 CFBundleExecutable
=====> [check-3] bundle 二进制原生启动（真实用户路径）：退出码 0
  ✅ 原生（cocoa）启动退出码 0
✅ 三条验收全过：bundle 自含、无 brew 依赖路径、可独立启动
```

三条断言各管一件事：主二进制依赖零 brew 路径；Frameworks 自含 12 个框架
且 Info.plist 合规；bundle 二进制按真实用户方式启动退出码 0。交付物
`build/NotepadPro.app` 拷到任意 Intel/Apple Silicon mac 即可双击运行。

## How It Works

**macdeployqt 做了什么。** 它读主二进制的依赖表，把每个 Qt 框架整体拷入
Contents/Frameworks，再把主二进制与框架之间的引用改写为 @rpath（运行时
按 bundle 内相对路径找库的占位前缀）。实测部署前 brew 引用 4 处、部署后
0 处——这个差值就是它的工作量。

**框架名不带 6。** Qt6 的框架目录仍叫 QtWidgets.framework（版本数字只在
CMake 目标名 Qt6::Widgets 里）。本项目验收脚本第一版写成 Qt6Widgets.framework
而误报缺失——发布脚本里的"常识"也要用断言验证。

**原生启动验收。** bundle 只带 cocoa 平台插件（offscreen 是开发插件，
macdeployqt 有意不部署），所以启动验收走真实用户路径：不带任何环境变量
直接执行 bundle 二进制。这比 offscreen 更接近"用户双击 .app"的语义。

**部署输出的噪音判读。** macdeployqt 对未用到的可选模块（QtSvg 等）会打
ERROR 行，但退出码是 0、核心框架照常入列——判断成败看退出码与断言，不看
ERROR 字样。部署全程日志落盘 logs/deploy_output.txt 供复查。

## Pitfalls & Q&A

- **现象：断言"Frameworks 缺 QtWidgets.framework"误报，目录明明在**。
  原因：断言按 Qt6 习惯写成 Qt6Widgets.framework，而框架目录名不带 6。
  解法：以 ls 实际输出为准写断言（本实验 check_bundle.sh 已修正）。
- **现象：脚本报 `APP（未部署态）: unbound variable`**。原因：UTF-8 locale
  下 bash 把全角括号并入变量名，`$APP（` 解析成未知变量。解法：变量后
  紧跟非 ASCII 字符时用 `${APP}` 花括号限定。
- **现象：bundle 二进制报 "Could not find the Qt platform plugin"**。原因：
  用 QT_QPA_PLATFORM=offscreen 启动发布物，而 bundle 有意不含 offscreen
  插件。解法：发布物启动走原生 cocoa 路径（check-3 的口径）。

**Q1：部署输出的 ERROR 行要不要修？** 分两类：未用可选模块的解析失败是
良性噪音（exit 0、核心框架齐）；若 QtCore/QtWidgets 解析失败则是真故障。
以退出码 + Frameworks 目录实况为准。

**Q2：发给别人的 .app 要签名吗？** 本实验未签名，接收方首次打开需右键
绕过 Gatekeeper（macOS 对未签名/未公证应用首次打开的安全拦截）。正式
分发加 codesign 与公证，属于发布工程进阶（工具链本机齐备，延伸方向）。

**Q3：为什么 offscreen 插件不进发布物？** 它是给自动化测试用的开发插件，
真实用户不需要；macdeployqt 默认只带 cocoa。测试用的开发 bundle 与发布
bundle 分工不同，别混为一谈。

**Q4：怎么确认"拷给谁都能跑"？** 本机无法真造一台无 Qt 的机器，等效断言
是 bundle 自含：依赖全部内嵌 + 零外部路径引用 + 原生启动退出码 0——三条
断言即"可分发"的工程定义。
