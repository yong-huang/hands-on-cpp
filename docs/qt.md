# 🖥️ Qt Widgets 桌面应用实战 12 小项目学习清单 · Todo List

> 通过 12 个小项目（每项目 40-220 行 C++ + CMakeLists.txt）从零做出能分发的 macOS 桌面应用：每项目一个可独立运行的小作品，收官交付两个 🏁 成品——完整记事本 + 自包含 .app 安装包
> 本机可跑：brew Qt 6.12.0 + cmake + Apple clang，零云依赖、全免费（2026-11-11 探针实测：offscreen 运行+截图 / QSignalSpy / QTest 合成事件 5/5 全过，结论见文末速查表）；GUI 验收统一走 `QT_QPA_PLATFORM=offscreen` 无头模式，断言全自动可复跑
> 实战递进型：项目间技能层层复用——信号槽/布局 → 事件/对话框/文件 → 模型视图/多线程 → 自绘控件；项目 11 🏁 终极串联完整记事本，项目 12 打包出厂
> 起点设定：C++ 基础走 docs/cpp.md（并行或先行）——本清单不重复讲 C++ 语法，遇到语言考点（RAII/lambda/智能指针）直接引用 cpp.md 对应项目
> 动手产物放 `qt/NN_短名/`，每项目一个独立目录、独立 CMake 工程
> 预计周期：6 周（每天 1-1.5 小时）

## 🤖 AI 辅助提示词速查

| 场景 | 提示词 |
|:---|:---|
| **开始一个新项目** | `我要开始 Qt 清单项目「[名称]」（docs/qt.md 项目 N）。请给完整 C++ 代码约 [行数] 行 + CMakeLists.txt，放 qt/NN_短名/，构建命令 cmake -B build -DCMAKE_PREFIX_PATH=$(brew --prefix qt) && cmake --build build。验收须在 QT_QPA_PLATFORM=offscreen 下全自动断言（QTest/QSignalSpy/QImage 像素断言），不用人工点界面。要点：[项目信息表要点]。附验收命令。只输出代码。` |
| **排障** | `qt/NN 项目 cmake 构建或运行出现 [现象]，报错：[粘贴]。环境：macOS arm64 + brew Qt 6 + Apple clang 21。请分析根因并给最小修复。` |
| **offscreen 验收失败排查（本清单特色）** | `我的 Qt 程序 offscreen 验收失败：[断言输出]。请解释 headless 模式下事件派发/渲染与真实窗口的差异，并给兼容两种模式的写法。` |
| **UI 走查** | `请针对 qt/NN 的 UI 截图（logs/*.png，QWidget::grab 生成）走查：间距、对齐、拉伸行为、深色模式适配，给布局参数或 QSS 修改建议。` |

## 📊 总进度

进度：█████░░░░░░░░░░░░░░░ 5/12 (42%)

| 阶段 | 项目数 | 已完成 |
|:---|:---:|:---:|
| 第一阶段：地基 —— 跑起来与两大基石 | 3 | 3 |
| 第二阶段：交互三件套 —— 事件/对话框/文件 | 3 | 3 |
| 第三阶段：规模化 —— 模型视图与后台任务 | 3 | 3 |
| 第四阶段：出手 —— 自绘控件与完整应用 | 3 | 3 |
| **合计** | **12** | **12** |

---

## 🗂️ 第一阶段：地基 —— 跑起来与两大基石（项目 1-3）

> **目标**：独立搭建 Qt 工程、吃透 Qt 的两大基石（信号槽元对象系统、布局系统），做出 3 个小而完整的可运行应用

### [x] 项目 1：构建体系与第一个窗口

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~50 行（main.cpp + CMakeLists.txt + build.sh） |
| **核心知识点** | CMake + find_package(Qt6 Widgets)、QApplication/QWidget/QPushButton、事件循环 exec()、moc 是什么为什么需要、Qt 模块化链接（Components）、QT_QPA_PLATFORM=offscreen 无头验收 |
| **技术栈** | brew Qt 6.12.0 ✅ 2026-11-11 实测、cmake 4.4 ✅ |
| **⚠️ 风险** | brew 的 qt 是 keg-only：CMAKE_PREFIX_PATH 必须指向 `$(brew --prefix qt)`，漏了 find_package 直接失败——写进 build.sh 一劳永逸 |
| **验收标准** | ① `./build.sh` 一条命令从零配置+构建成功；② `QT_QPA_PLATFORM=offscreen ./build/app` 自动运行退出码 0，且窗口 `grab()` 截图存 `logs/first_window.png`（人工目检通过）；③ 故意注释掉 CMakeLists 里 `Qt6::Widgets` 链接行，复现 undefined reference to `QApplication` 类链接错误并记录报错原文（吃透 Qt 按模块链接） |

**🤖 开始提示词**：
> `我要开始 Qt 清单项目「构建体系与第一个窗口」（docs/qt.md 项目 1）。给 main.cpp 约 50 行（QApplication + QWidget 窗口 + QPushButton 点击改窗口标题 + 定时器 2 秒后自动退出）+ CMakeLists.txt（find_package Qt6 Widgets）+ build.sh（含 CMAKE_PREFIX_PATH=$(brew --prefix qt) 与 QT_QPA_PLATFORM=offscreen 运行、QWidget::grab 截图存 logs/）。验收三条见 docs/qt.md。只输出代码与脚本。`

**完成日期**：2026-11-12
**踩坑记录**：① 摘链接实验：连 include 一起摘会在编译期报 file not found，须只摘链接职责才复现 undefined symbols；② qDebug 走 stderr，脚本 tee 捕获要 2>&1；③ 首跑 offscreen 有一次 Sans Serif 字体警告，不影响断言

---

### [x] 项目 2：信号槽与元对象系统 —— 温度换算器

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~120 行（含 QTest 单测） |
| **核心知识点** | connect 四种写法（函数指针/lambda/成员函数/Qt4 宏语法对比）、自定义信号 emit、Q_OBJECT 宏与 moc 产物、Q_PROPERTY（READ/WRITE/NOTIFY）、QMetaObject::invokeMethod 反射调用、QSignalSpy 单测、disconnect 与连接类型（Direct/Queued 初识） |
| **技术栈** | Qt6::Widgets + Qt6::Test（QSignalSpy） |
| **前置** | 项目 1 |
| **⚠️ 风险** | 自定义 QObject 子类忘写 Q_OBJECT 是新手第一大坑：故意删掉一次复现 moc 报错，记录进踩坑 |
| **验收标准** | ① QSignalSpy 捕获自定义信号 `converted(double)`：输入 25℃ → spy.count()==1 且参数 77.0（qFuzzyCompare 断言）；② `QMetaObject::invokeMethod` 按字符串名调用槽成功且返回值断言；③ disconnect 后再次 emit，spy.count() 保持不变断言 |

**🤖 开始提示词**：
> `我要开始 Qt 清单项目「信号槽与元对象系统：温度换算器」（docs/qt.md 项目 2）。约 120 行：① temperature.h 自定义 QObject 子类（Q_OBJECT、Q_PROPERTY celsius、信号 converted(double)、槽 setCelsius 换算发信号）；② main.cpp 简单 UI（输入框+按钮+标签）用函数指针/lambda 两种 connect 各接一处；③ test_temperature.cpp 用 QSignalSpy 覆盖验收三条断言（invokeMethod 按名调用含在内）+ CMakeLists（Qt6::Widgets + Qt6::Test，enable_testing）。只输出代码。`

**完成日期**：2026-11-12
**踩坑记录**：① Qt 6.12 起 QSignalSpy 只继承 QList 不再是 QObject，不能作 disconnect 接收者（编译期报 no known conversion），测试改用普通 QObject 接收者；② QTest Totals 把 initTestCase/cleanupTestCase 计入总数（3 个测试报 5）脚本按 0 failed 判定；③ 删 Q_OBJECT 后 connect 的 static_assert 编译期即拦截，报错关键句 No Q_OBJECT in the class with the signal

---

### [x] 项目 3：布局系统与常用控件 —— 联系人表单

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~130 行（含 QTest） |
| **核心知识点** | QVBoxLayout/QHBoxLayout/QGridLayout/QFormLayout 嵌套、stretch 与 spacer、QLineEdit/QTextEdit/QComboBox/QCheckBox/QSpinBox/QSlider、QIntValidator 与 QRegularExpressionValidator、信号驱动状态联动（enabled 切换）、setTabOrder |
| **技术栈** | Qt6::Widgets + Qt6::Test |
| **前置** | 项目 2 |
| **验收标准** | ① 邮箱非法输入 validator 返回 Invalid、合法返回 Acceptable（两态 QValidator::State 断言）；② 必填项（姓名/邮箱）任一为空 → 提交按钮 disabled，填齐后 enabled（信号驱动联动断言）；③ resize(400×300) 与 resize(800×600) 后遍历断言所有子控件 geometry 都在窗口 rect 内（布局自适应不越界） |

**🤖 开始提示词**：
> `我要开始 Qt 清单项目「布局系统与常用控件：联系人表单」（docs/qt.md 项目 3）。约 130 行：① form_window.h/.cpp：QFormLayout 表单（姓名 QLineEdit、年龄 QSpinBox+QSlider 联动、邮箱 QLineEdit+QRegularExpressionValidator、备注 QTextEdit、提交 QPushButton）；② 必填校验驱动提交按钮 enabled 联动；③ test_form.cpp 用 QTest 覆盖验收三条（validator 两态、按钮联动、双尺寸 resize 越界遍历断言）+ CMakeLists。只输出代码。`

**完成日期**：2026-11-12
**踩坑记录**：① "abc" 是 Intermediate 不是 Invalid——QRegularExpressionValidator 三态语义（可补全即 Intermediate），按三态重构断言；② QLineEdit::setText 不经过 validator，提交槽需复核；③ 修完源码后 observe 不会自动重编译，须先 apply 再 observe

---

## 🗂️ 第二阶段：交互三件套 —— 事件/对话框/文件（项目 4-6）

> **目标**：拿下 GUI 应用的交互内核——事件分发、对话框体系、文件持久化；到这里你能独立写出「能日用」的编辑器雏形

### [x] 项目 4：事件系统与事件过滤器 —— 编辑器雏形

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~120 行（含 QTest） |
| **核心知识点** | 事件循环与 event() 分发链、mousePressEvent/keyPressEvent/closeEvent 重写、accept()/ignore() 语义、eventFilter 与 installEventFilter、QShortcut/QKeySequence 快捷键、QCloseEvent 拦截未保存关闭 |
| **技术栈** | Qt6::Widgets + Qt6::Test（QTest 事件合成） |
| **前置** | 项目 3 |
| **⚠️ 风险** | QTest 合成事件绕过窗口管理器直接派发到控件，与真实鼠标键盘行为有差异（如合成事件不触发窗口激活）——差异现象记录进踩坑，验收以合成事件为准 |
| **验收标准** | ① QTest::mouseClick + keyClicks 合成鼠标键盘事件，事件日志按预期顺序记录（逐行断言）；② eventFilter 拦截子控件的特定按键改写行为（拦截生效断言 + 未拦截事件继续传播断言）；③ QTextEdit 有未保存修改时 close() 被 closeEvent 拦截（窗口 isVisible()==true 断言），标记已保存后再次 close() 正常销毁 |

**🤖 开始提示词**：
> `我要开始 Qt 清单项目「事件系统与事件过滤器：编辑器雏形」（docs/qt.md 项目 4）。约 120 行：① editor_window.h/.cpp：QTextEdit 窗口 + 重写 closeEvent（脏数据弹确认）+ 主窗口 installEventFilter 到 QTextEdit（拦截 Tab 改为插入四空格）+ QShortcut(Ctrl+S) + 全部事件写日志到 QVector；② test_events.cpp 用 QTest::keyClicks/mouseClick 合成事件覆盖验收三条断言 + CMakeLists。只输出代码。`

**完成日期**：2026-11-12
**踩坑记录**：① offscreen 下模态 QMessageBox::question 的 exec 永远等不到点击——把确认做成注入钩子（setConfirmHook）是标准解法；② QTest 合成事件 sendEvent 直达控件，installEventFilter 照样拦得到；③ Ctrl 的按下本身也是一条 KeyPress 事件（16777249），先于快捷键触发记录

---

### [x] 项目 5：对话框全家桶与自定义 QDialog

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~140 行（含 QTest） |
| **核心知识点** | QFileDialog/QColorDialog/QFontDialog/QInputDialog/QMessageBox 五大标准对话框、模态 exec() vs 非模态 show()/open()、自定义 QDialog（accept/reject/result、自定义信号回传数据）、QDialogButtonBox、对话框与父窗口数据交换的正确姿势 |
| **技术栈** | Qt6::Widgets + Qt6::Test |
| **前置** | 项目 4 |
| **⚠️ 风险** | 标准对话框静态方法（如 QColorDialog::getColor）exec 阻塞等人工点击，offscreen 下会挂死——验收一律走「实例化 + setCurrentXXX + 编程 accept()」路径，静态方法只留在注释里对比 |
| **验收标准** | ① 自定义「查找对话框」：程序化 setFindText + accept() 后父窗口拿到查找词（断言），reject 路径 result()==QDialog::Rejected 断言；② QColorDialog 实例化设 currentColor + 编程 accept() 后 result() 颜色一致断言（全程零人工点击）；③ 非模态对话框 show() 后主窗口编程触发的槽仍立即响应（标志位断言），与模态 exec() 阻塞行为的差异注释记录 |

**🤖 开始提示词**：
> `我要开始 Qt 清单项目「对话框全家桶与自定义 QDialog」（docs/qt.md 项目 5）。约 140 行：① find_dialog.h/.cpp 自定义查找对话框（QLineEdit + 大小写 QCheckBox + QDialogButtonBox，accept 时发 findRequested(text, cs) 信号）；② main_window.h/.cpp 菜单挂五个标准对话框入口（仅构造实例不 exec）+ 查找结果高亮；③ test_dialogs.cpp 编程化覆盖验收三条 + CMakeLists。注意标准对话框静态阻塞方法一律不调用。只输出代码。`

**完成日期**：2026-11-12
**踩坑记录**：① QColorDialog::getColor 静态方法 exec 阻塞挂死 offscreen——实例化+setCurrentColor+accept 是零点击路径；② find_dialog.h 漏 #include <QPushButton> 报 incomplete type（QDialogButtonBox 只前向声明）；③ 弹窗先 emit 数据再 accept()，顺序反了接收方拿到已析构对象

---

### [x] 项目 6：文件 IO 与持久化 —— 编辑器内核

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~140 行（含 QTest） |
| **核心知识点** | QFile + QTextStream（QIODevice::Text、UTF-8 显式编码、BOM）vs QDataStream（二进制、setVersion 版本兼容）、QFileInfo 元信息、QDir/QDirIterator 目录遍历、QSettings 两种用法（组织名默认位置 vs 指定 ini 文件）、QTemporaryDir 测试隔离 |
| **技术栈** | Qt6::Widgets + Qt6::Test |
| **前置** | 项目 5 |
| **验收标准** | ① QTextStream 显式 UTF-8 写读中文多行文本 round-trip 逐字符一致断言；② QDataStream 基本类型 + QVector 容器 round-trip 断言，加 setVersion(Qt_6_x) 后「新版本写、旧版本读」的兼容行为实验记录；③ QSettings（QTemporaryDir 下指定 ini 文件）保存/恢复窗口 geometry 与最近文件列表 round-trip 断言，且最近文件「最多 5 条 + 重复项去重置顶」逻辑单测断言 |

**🤖 开始提示词**：
> `我要开始 Qt 清单项目「文件 IO 与持久化：编辑器内核」（docs/qt.md 项目 6）。约 140 行：① file_io.h/.cpp：saveText/loadText（QTextStream 显式 UTF-8）、saveBinary/loadBinary（QDataStream + setVersion）、recent_files.h：QSettings 封装的最近文件列表（add 去重置顶、上限 5 条）；② test_file_io.cpp 用 QTemporaryDir 隔离环境覆盖验收三条 + CMakeLists。只输出代码。`

**完成日期**：2026-11-12
**踩坑记录**：① QCOMPARE 宏被花括号列表里的逗号劈开（too many arguments）——期望值先赋具名变量；② QTextStream 不设编码走本地默认，中文跨环境乱码，两侧显式 UTF-8；③ 跨版本读二进制：头部 int 实测可读，复杂结构必须两端同一 setVersion

---

## 🗂️ 第三阶段：规模化 —— 模型视图与后台任务（项目 7-9）

> **目标**：从「一个窗口几十个控件」升级到「万行数据 + 后台线程不卡 UI」——桌面应用与玩具的分水岭

### [x] 项目 7：Item 控件三件套 —— 本地音乐库列表

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~130 行（含 QTest） |
| **核心知识点** | QListWidget/QTableWidget/QTreeWidget 三件套、QTableWidgetItem 属性与图标、右键菜单（customContextMenuRequested + QMenu + QAction）、选中模式与 itemSelectionChanged、QSplitter 多面板组合 |
| **技术栈** | Qt6::Widgets + Qt6::Test |
| **前置** | 项目 3 |
| **⚠️ 风险** | 本项目是「item 控件速成」；它与项目 8 的 Model/View 是两条路线——验收里专门留一条性能对比观察，为项目 8 铺垫 |
| **验收标准** | ① 程序化填充 50 首曲目（标题/时长/艺术家三列）后 rowCount 断言，过滤关键词后可见行数断言；② 右键菜单 action（标记喜欢）编程触发后对应 item 状态变化断言；③ QTreeWidget 按艺术家分组三级层级，expandAll/collapse 后展开状态断言 |

**🤖 开始提示词**：
> `我要开始 Qt 清单项目「Item 控件三件套：本地音乐库列表」（docs/qt.md 项目 7）。约 130 行：① music_library.h/.cpp：QSplitter 左 QTreeWidget（艺术家→专辑→曲子三级）右 QTableWidget（曲目三列），QListWidget 最近播放；customContextMenuRequested 挂「标记喜欢/移除」菜单；② test_music.cpp 程序化填充与验收三条断言 + CMakeLists。只输出代码。`

**完成日期**：2026-11-12
**踩坑记录**：① QTableWidget::rowAt 只吃 Y 坐标（行轴），传 QPoint 编译失败——rowAt(pos.y())；② menu.exec 会阻塞测试，把 QAction 做成常驻成员、真人右键与测试 trigger 同路径；③ 过滤用 setRowHidden 不动数据，rowCount 恒为 50

---

### [x] 项目 8：Model/View 正统 —— 可搜索任务清单

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~150 行（含 QTest） |
| **核心知识点** | QAbstractListModel（rowCount/data/headerData/flags）、Qt::DisplayRole/UserRole/CheckStateRole 角色体系、setData + dataChanged 通知、QSortFilterProxyModel（filterRegularExpression/sortRole）、view 与 model 解耦的本质、对比 item 控件万行性能 |
| **技术栈** | Qt6::Widgets + Qt6::Test |
| **前置** | 项目 7（对比铺垫） |
| **验收标准** | ① 自定义模型 10000 行 + QSortFilterProxyModel 关键词过滤后 proxy rowCount() 与首尾内容断言；② setData 勾选完成 → dataChanged 被 QSignalSpy 捕获且 model->data() 读回状态一致断言；③ 万行插入 QElapsedTimer 计时 < 200ms 断言（对比项目 7 同规模 QTableWidget 填充耗时，两数据都落盘记录） |

**🤖 开始提示词**：
> `我要开始 Qt 清单项目「Model/View 正统：可搜索任务清单」（docs/qt.md 项目 8）。约 150 行：① task_model.h/.cpp 自定义 QAbstractListModel（标题/完成状态/优先级三角色，setData 支持勾选发 dataChanged）；② main.cpp QListView + QLineEdit 过滤（filterRegularExpression）+ 表头点击排序；③ test_model.cpp 万行数据覆盖验收三条（含与 QTableWidget 填充的耗时对比记录）+ CMakeLists。只输出代码。`

**完成日期**：2026-11-12
**踩坑记录**：① 排序断言写"首行是 499"失败（实际 409）：409~499 优先级同为 9，稳定排序取最前——断言排序键不断言并列项名字；② 万行装载 model 0ms vs QTableWidget 6ms（6 倍差）；③ setData 写完必须 emit dataChanged，漏发视图不刷新

---

### [x] 项目 9：后台任务与多线程 —— 批量图片处理器

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~150 行（含 QTest） |
| **核心知识点** | QThread 两种姿势（继承 run vs Worker+moveToThread）、QtConcurrent::run/map + QFutureWatcher、跨线程信号 QueuedConnection 与事件循环依赖、GUI 类线程亲缘（QWidget 只能主线程碰）、QThreadPool 复用、图片素材程序化生成（QImage 画）不依赖外部文件 |
| **技术栈** | Qt6::Widgets + Qt6::Concurrent + Qt6::Test |
| **前置** | 项目 2（连接类型）、8 |
| **⚠️ 风险** | Qt6::Concurrent 需单独 find_package 链接；worker 线程严禁直接碰 QWidget——违反一次复现崩溃/断言，记录进踩坑 |
| **验收标准** | ① 10 张程序生成的 QImage 并发缩放：每张处理线程对象 ≠ 主线程对象（QThread::currentThread 指针逐张断言）；② QFutureWatcher::finished 后主线程槽被调用且其运行线程 == 主线程（指针相等断言）；③ 中途设置取消标志，已完成数与取消时机一致断言 + 主线程期间 UI 槽仍响应（标志位断言不卡界面） |

**🤖 开始提示词**：
> `我要开始 Qt 清单项目「后台任务与多线程：批量图片处理器」（docs/qt.md 项目 9）。约 150 行：① image_worker.h：Worker QObject（moveToThread 版处理函数 + QtConcurrent::run 版各一个，处理 QImage::scaled）；② batch_window.h/.cpp：列表显示进度（QProgressBar×N 或状态列），QFutureWatcher 回主线程刷新；③ test_threads.cpp 程序生成 10 张图覆盖验收三条（线程指针断言、取消、UI 不卡）+ CMakeLists（含 Qt6::Concurrent）。只输出代码。`

**完成日期**：2026-11-12
**踩坑记录**：① progressValueChanged 参数是"已完成张数"不是行号，按计数填亮前 v 根条；② 取消窗口由线程池并发度决定：默认并发下 10 张同时开工取消失效，压到 2 线程才测出 6/10；③ waitForFinished 锁事件循环，测试用 qWait 自旋；④ const 方法锁 mutable QMutex；⑤ 成员函数遮蔽全局同名函数，需 ::startBatch 显式限定

---

## 🗂️ 第四阶段：出手 —— 自绘控件与完整应用（项目 10-12）

> **目标**：从「用控件」到「造控件」，再到把全部技能组装成两个可分发成品——作品集收官

### [x] 项目 10：QPainter 与自定义控件 —— 绘图板

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~160 行（含 QTest） |
| **核心知识点** | paintEvent 与 QPainter 状态机、QPen/QBrush/QGradient、QPixmap 双缓冲、update() 调度（合并重绘）、鼠标轨迹采样画线、QWidget::grab 离屏渲染、QImage::pixelColor 像素级验收、undo 栈（QStack 或 QUndoStack 选做） |
| **技术栈** | Qt6::Widgets + Qt6::Test |
| **前置** | 项目 4、9 |
| **验收标准** | ① QTest 合成 mousePress/mouseMove/mouseRelease 画一条线：grab 转 QImage 后线上 pixelColor ≠ 白色背景、线外 == 白色（像素级断言）；② 保存 PNG → 重新加载尺寸一致断言 + undo 一步后画布回到前一状态（与历史快照像素一致断言）；③ resize 放大窗口后旧内容仍保留（双缓冲不丢内容断言） |

**🤖 开始提示词**：
> `我要开始 Qt 清单项目「QPainter 与自定义控件：绘图板」（docs/qt.md 项目 10）。约 160 行：① canvas.h/.cpp 自定义 QWidget：QPixmap 双缓冲、paintEvent 全量重绘、鼠标按下/拖动/抬起画线（QVector<QLine> 轨迹）、undo 弹回上一步、saveToFile 存 PNG；② main.cpp 工具条（颜色/清空/撤销/保存）；③ test_canvas.cpp QTest 合成拖拽覆盖验收三条像素断言 + CMakeLists。只输出代码。`

**完成日期**：2026-11-12
**踩坑记录**：① 像素断言三要素：不开抗锯齿、采样点按几何手算（笔宽 4 覆盖 y=48~52）、正反两点一起断言；② demo 采样 (100,80) 不在对角线上（实际过 (100,84)）——活教训；③ demo 用 QTest 合成输入需链 Qt6::Test；④ resize 内容原位贴回新白底

---

### [x] 项目 11：🏁 终极串联 —— 完整记事本 Notepad Pro

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~220 行（本清单唯一超过 200 行的项目，允许拆两次会话完成） |
| **核心知识点** | QMainWindow 菜单栏/工具栏/状态栏、QAction 体系与快捷键、新建/打开/保存/另存为全流程（脏标志 * 标题联动）、closeEvent 拦截三选一对话框、查找对话框（复用项目 5）、QSettings 恢复几何与最近文件（复用项目 6）、字号字体设置——串联项目 2/3/4/5/6 全部技能 |
| **技术栈** | Qt6::Widgets + Qt6::Test |
| **前置** | 项目 4、5、6（强依赖）；2、3（复用） |
| **⚠️ 风险** | 220 行一次性生成质量会掉：提示词里拆两步——先核心文件流程，再菜单/设置/最近文件 |
| **验收标准** | ① 程序化场景脚本全程断言：新建→keyClicks 输入→脏标志出现→saveAs 到 QTemporaryDir→内容一致→重开一致；② 未保存 close() 被拦截（isVisible()==true）→ 程序化选择保存 → 进程退出码 0；③ 最近文件最多 5 条且去重置顶断言 + QSettings 恢复窗口 geometry 断言（临时 ini 隔离） |

**🤖 开始提示词**：
> `我要开始 Qt 清单项目「终极串联：完整记事本 Notepad Pro」（docs/qt.md 项目 11，分两步给代码）。第一步约 120 行：QMainWindow + 菜单/工具栏/状态栏/QAction 全套 + QTextEdit + 新建/打开/保存/另存为（脏标志 * 标题 + closeEvent 三选一 QMessageBox）+ test_notepad.cpp 覆盖验收①②。第二步约 100 行：查找对话框（复用 qt/05）+ QSettings 几何恢复 + 最近文件菜单（复用 qt/06 封装）+ 验收③断言。全程 offscreen 程序化驱动，零人工点击。只输出代码。`

**完成日期**：2026-11-12
**踩坑记录**：① 构造顺序即生死：buildMenus 在 m_find 创建前执行，连接未初始化裸指针 → SIGBUS（Bus error 10）；② QTest::keyClicks 只支持 ASCII，中文/换行直接 abort——中文走 setPlainText 再显式 setModified(true)（setPlainText 会重置脏标志）；③ demo 关掉唯一窗口 = 应用退出，先 setQuitOnLastWindowClosed(false)；④ QMainWindow 家族头文件（QMenu/QStatusBar/QToolBar）需显式 include，基类只前向声明

---

### [x] 项目 12：出厂发布 —— macdeployqt 打包与分发

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~40 行 CMake Release 配置 + deploy.sh + check_bundle.sh |
| **核心知识点** | .app bundle 结构（Contents/MacOS/Frameworks/Resources/Info.plist）、macdeployqt 做了什么（拷贝框架 + 修 rpath + 部署插件 + icns 图标）、otool -L / install_name_tool 检查依赖、CMAKE_BUILD_TYPE=Release、（了解即可）windeployqt/linuxdeployqt 跨平台对照 |
| **技术栈** | macdeployqt ✅ 探活于 `$(brew --prefix qt)/bin/macdeployqt`（打包功能项目 12 开工实测）、otool ✅ 随 Xcode CLT |
| **前置** | 项目 11（打包对象就是它） |
| **⚠️ 风险** | 跨平台打包仅文档了解不在本机验证；「发给无 Qt 机器能跑」无法本机自证——用「bundle 内自含 + 无 homebrew 引用」作为等效断言 |
| **验收标准** | ① Release 构建 + macdeployqt 后 `otool -L` 主二进制与全部依赖 grep 断言：零 `/opt/homebrew` 引用（全部指向 @executable_path/../Frameworks）；② check_bundle.sh 断言 Contents/Frameworks/ 下存在 Qt6Widgets 等 framework 且 Info.plist 含 CFBundleExecutable；③ Release 版 offscreen 启动退出码 0 |

**🤖 开始提示词**：
> `我要开始 Qt 清单项目「出厂发布：macdeployqt 打包」（docs/qt.md 项目 12）。给项目 11 记事本加 Release 打包链路：① CMakeLists 增加 Release/install 目标（MACOSX_BUNDLE）；② deploy.sh：cmake Release 构建 → $(brew --prefix qt)/bin/macdeployqt → otool -L 检查；③ check_bundle.sh：grep 断言零 /opt/homebrew 引用 + Frameworks 目录自含 + offscreen 启动退出码 0。只输出代码与脚本。`

**完成日期**：2026-11-12
**踩坑记录**：① macdeployqt 对未用可选模块打 ERROR 行是良性噪音（exit 0、12 框架照常入列），成败看退出码+断言；② Qt6 框架目录名不带 6：QtWidgets.framework（断言写 Qt6Widgets 误报缺失）；③ bundle 有意不含 offscreen 插件——发布物启动验收走原生 cocoa；④ UTF-8 locale 下 bash 把全角括号并入变量名：$APP（ 报 unbound variable，用 ${APP} 限定

---

## 📅 周计划

| 周次 | 内容 | 项目数 |
|:---|:---|:---:|
| **第 1 周** | 项目 1-2（构建体系 / 信号槽与元对象）| 2 |
| **第 2 周** | 项目 3-4（布局控件 / 事件系统）| 2 |
| **第 3 周** | 项目 5-6（对话框 / 文件 IO）| 2 |
| **第 4 周** | 项目 7-8（item 控件 / Model-View）| 2 |
| **第 5 周** | 项目 9-10（多线程 / QPainter 绘图板）| 2 |
| **第 6 周** | 项目 11-12（🏁 完整记事本 / 打包发布）| 2 |

## 🏆 里程碑

- [x] **完成项目 1-3** → Qt 地基过关：独立建工程、信号槽/moc 原理讲得清、布局自适应随手写
- [x] **完成项目 4-6** → 交互内核过关：事件分发、对话框体系、文件持久化能支撑一个编辑器雏形
- [x] **完成项目 7-9** → 规模化过关：万行数据 Model/View + 后台线程不卡 UI 的应用能独立完成
- [x] **完成项目 10-12** → 出手交付：自绘控件 + 🏁 完整记事本 + 自包含 .app 安装包，作品集 +2

## 📝 每日日志

| 日期 | 项目 | 耗时 | 收获 | 踩坑 |
|:---|:---|:---:|:---|:---|
| 2026-11-12 | 项目 1-5 | ~5h | offscreen+编程化点击验收体系建立；评审闭环 4 轮 28 条 FAIL 全修复 | 见各项目踩坑记录 |
| 2026-11-12 | 项目 6-10 | ~5h | Model/View 万行实测 6 倍差；多线程取消=压并发才测得出；像素断言三要素 | 见各项目踩坑记录 |
| 2026-11-12 | 项目 11-12 | ~2.5h | 钩子注入模式贯穿全验收；macdeployqt 三断言（4→0 引用）；12 篇 README 评审闭环全过 | 见各项目踩坑记录 |
| | | | | |

## 🔧 环境配置

```bash
# 0. 已就绪（2026-11-11 实测，无需安装）
#    Qt 6.12.0（brew install qt，keg-only）✅
#      模块：Qt6::Widgets / Qt6::Test / Qt6::Concurrent 的 CMake 配置齐全（探针全过）
#      macdeployqt：$(brew --prefix qt)/bin/macdeployqt ✅ 探活
#    Apple clang 21、cmake 4.4.4、make ✅
#    ⚠️ 裸命令 qmake 指向 anaconda 的 Qt 5.15.2（PATH 遮蔽，2026-11-11 实测）——
#       永远用 CMAKE_PREFIX_PATH 或全路径，本清单统一 CMake 构建，不碰命令行 qmake
#    换机重装参考：HOMEBREW_BOTTLE_DOMAIN=https://mirrors.ustc.edu.cn/homebrew-bottles brew install qt
#      （直连 ghcr 下载会停滞在 0 KB/s，2026-11-11 实测；USTC 镜像约 4MB/s）
# 1. 每项目统一构建模板（qt/NN_xxx/ 下独立 CMake 工程）
#    cmake -B build -DCMAKE_PREFIX_PATH="$(brew --prefix qt)" && cmake --build build
#    无头验收：QT_QPA_PLATFORM=offscreen ./build/app        # 全自动断言
#    有头目检：./build/app                                   # 真窗口看效果（第 1 项目建 build.sh 时写好两种模式）
# 2. 本机不可用 / 不作基线（不要踩坑）
#    anaconda Qt 5.15.2 ❌ anaconda 自带旧版，Qt5 API 与 Qt6 有差异，不作学习基线
#    Qt 官方在线安装器 ❌ 需注册账号，brew 已覆盖，不需要
# 3. offscreen 验收要点
#    标准对话框静态方法（getColor/getText…）offscreen 下会阻塞 → 一律实例化 + 编程 accept()
#    QTest 合成事件可直接对未显示控件派发；涉及 show() 的断言在 offscreen 下照常工作
#    首跑会报一次 "Sans Serif" 字体警告（字体映射 ~57ms），不影响断言与截图，忽略
```

## ⚠️ 与已有清单的关系

| 已有清单 | 关系 |
|:---|:---|
| `docs/cpp.md`（C++ 核心概念与现代特性 27 项目） | **互补两条线，无重叠项目**：cpp.md 是 C++ 语言面试备考线（考点驱动）；本清单是 Qt 框架实战线（作品导向）。分工：C++ 语言知识点（RAII/移动语义/lambda/智能指针/模板）一律引用 cpp.md 对应项目不重复覆盖（如 lambda 捕获陷阱 → cpp.md 项目 13；智能指针 → cpp.md 项目 5）；cpp.md 不涉及 GUI/框架层知识，本清单全部自含。跳过项：Qt 开发岗面试真题不作考点引用——实战中顺带理解信号槽/moc 原理即可，面试需求请另行开线 |

## ⚠️ 能力实测结论表

| 能力 | 用在哪 | 实测结论 |
|:---|:---|:---|
| brew `qt` 安装（arm64 bottle） | 全清单基线 | ✅ 2026-11-11 装好 Qt 6.12.0（keg-only）。⚠️ 直连 ghcr 停滞 0 KB/s，切 USTC 镜像 `HOMEBREW_BOTTLE_DOMAIN=https://mirrors.ustc.edu.cn/homebrew-bottles` 后约 4MB/s 完成 |
| CMake find_package(Qt6) + Widgets/Test 链接 + AUTOMOC | 全清单、项目 9（Concurrent 配置已确认存在） | ✅ 2026-11-11 探针实测：配置 1.0s，双目标构建链接全过 |
| `QT_QPA_PLATFORM=offscreen` 运行 QWidget + grab() 截图 | 全清单验收核心机制 | ✅ 2026-11-11 探针实测：退出码 0，grab 存 400×300 PNG 成功 |
| QTest 合成事件 + QSignalSpy + invokeMethod 按名调用 | 项目 2-11 验收 | ✅ 2026-11-11 探针实测：5/5 通过（99ms），keyClicks 合成输入 offscreen 正常 |
| macdeployqt 随 brew 附带 | 项目 12 | ✅ 探活存在 `$(brew --prefix qt)/bin/macdeployqt`；打包功能待项目 12 开工实测 |
| anaconda Qt 5.15.2（qmake 3.1） | 曾考虑的基线 | ❌ 不作基线：anaconda 自带 Qt5，API 与 Qt6 有差异；且裸 qmake 会遮蔽 brew 安装（PATH 靠前），已记入环境配置 |
| Qt 官方在线安装器 | 备用安装方案 | ❌ 不需要：需注册账号，brew 覆盖同样内容 |
