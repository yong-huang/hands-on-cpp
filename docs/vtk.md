# 🔬 VTK 科学可视化实战 12 小项目学习清单 · Todo List

> 通过 12 个小项目（每项目 60-160 行 C++ + CMakeLists.txt）掌握 VTK 渲染管线到科研出图全流程：数据全程序化生成零下载依赖，收官交付两个 🏁 成品——一键出图工具 + Qt 桥接三维查看器
> 本机可跑：brew VTK 9.7.2 + cmake + Apple clang，零云依赖、全免费（2026-11-11 探针实测：offscreen 渲染+w2i 截图+像素断言 PASS，Qt 支持与导出模块全部探活，结论见文末速查表）；验收统一 **offscreen 渲染 + vtkWindowToImageFilter 存 PNG + 像素断言**，全自动可复跑，不需要人眼看图
> 实战递进型：渲染管线 → 过滤器组合 → 交互与体渲染 → 科研出图 → 框架桥接；项目 10 ⛓️ 管线集成点，项目 11/12 🏁 成品收官
> 起点设定：C++ 基础走 docs/cpp.md（并行或先行）；仅项目 12 依赖 docs/qt.md 项目 1-5 先行（Qt 桥接），其余项目与 Qt 零依赖
> 动手产物放 `vtk/NN_短名/`，每项目一个独立目录、独立 CMake 工程
> 预计周期：6 周（每天 1-1.5 小时）

## 🤖 AI 辅助提示词速查

| 场景 | 提示词 |
|:---|:---|
| **开始一个新项目** | `我要开始 VTK 清单项目「[名称]」（docs/vtk.md 项目 N）。请给完整 C++ 代码约 [行数] 行 + CMakeLists.txt，放 vtk/NN_短名/，find_package(VTK REQUIRED) + ${VTK_LIBRARIES} 链接。验收统一 offscreen：renderWindow->SetOffScreenRendering(1) → Render() → vtkWindowToImageFilter 写 PNG 到 logs/，再给一个 assert_xxx.cpp（或脚本）做像素断言。数据一律程序化生成，不读外部数据文件。要点：[项目信息表要点]。附验收命令。只输出代码。` |
| **排障** | `vtk/NN 项目构建或渲染出现 [现象]，报错：[粘贴]。环境：macOS arm64 + brew VTK 9.7 + Apple clang 21，offscreen 渲染。请分析根因并给最小修复。` |
| **像素断言失败排查（本清单特色）** | `我的 VTK offscreen 验收 PNG 断言失败：[期望 vs 实际描述]。请给可能原因清单（管线未 Update/相机未 Reset/背景色误判/w2i 缓冲未读）并逐项给自查代码。` |
| **管线数据流追踪** | `请解释本项目 Source→Filter→Mapper 链每一级的输入输出数据类型（vtkPolyData/vtkImageData/点数据数组）与 GetOutputPort 传递关系，画 ASCII 数据流图，并指出哪一步标量数组会丢失。` |

## 📊 总进度

进度：░░░░░░░░░░░░░░░░░░░░ 0/12 (0%)

| 阶段 | 项目数 | 已完成 |
|:---|:---:|:---:|
| 第一阶段：渲染管线与第一张图 | 3 | 0 |
| 第二阶段：过滤器与数据集 | 3 | 0 |
| 第三阶段：交互与科学可视化深化 | 3 | 0 |
| 第四阶段：出图与框架桥接 | 3 | 0 |
| **合计** | **12** | **0** |

---

## 🗂️ 第一阶段：渲染管线与第一张图（项目 1-3）

> **目标**：徒手搭起 Source→Filter→Mapper→Actor→Renderer 五级管线，吃透 VTK 对象模型与颜色映射——后续一切项目的地基

### [ ] 项目 1：渲染管线解剖与第一个渲染

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~60 行（main.cpp + CMakeLists.txt） |
| **核心知识点** | 五级渲染管线（Source/Mapper/Actor/Renderer/RenderWindow）、vtkRenderWindow::SetOffScreenRendering 离屏渲染、vtkWindowToImageFilter 截图、相机三要素（position/focalPoint/viewUp）与 ResetCamera、统一背景色约定（0.1,0.2,0.3 深蓝，用于像素断言区分黑图错误） |
| **技术栈** | brew VTK 9.7.2 ✅ 2026-11-11 实测、cmake 4.4 ✅ |
| **⚠️ 风险** | offscreen + w2i 截图是全清单验收地基，开工前探针必须全过（见环境配置实测表） |
| **验收标准** | ① offscreen 渲染球体 → w2i 存 PNG → 读回统计非背景像素占比 >5% 断言；② 相机绕物体 3 个方位各存一张 PNG，三张图中心区域像素互不相同断言（相机真的在动）；③ 两类典型错误复现记录：漏 Render() 得全背景图、漏 ResetCamera() 物体出视野（黑图/空图像素统计落盘） |

**🤖 开始提示词**：
> `我要开始 VTK 清单项目「渲染管线解剖与第一个渲染」（docs/vtk.md 项目 1）。约 60 行：vtkSphereSource → vtkPolyDataMapper → vtkActor → vtkRenderer（背景 0.1,0.2,0.3）→ vtkRenderWindow（SetOffScreenRendering(1)），相机绕 z 轴 3 方位渲染 3 张 PNG 到 logs/（vtkWindowToImageFilter），另给 assert_pipeline.cpp 读 PNG 统计非背景像素占比并断言。CMake 用 find_package(VTK REQUIRED)。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 2：对象模型与文件 IO —— vtkNew/vtkSmartPointer 与格式往返

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~80 行 |
| **核心知识点** | vtkNew/vtkSmartPointer/vtkWeakPtr 三种智能指针选型、引用计数底层（与 cpp.md 项目 5 手写 SharedPtr 对照）、GetOutputPort/SetInputConnection 管线连接与按需执行、reader/writer 体系（STL/PLY/vtp）、vtkPolyData 结构（points/cells/point data/cell data） |
| **技术栈** | VTK 9.7 IO 模块（vtkIOGeometry/vtkIOXML） |
| **前置** | 项目 1 |
| **验收标准** | ① vtkSphereSource 写 STL → 读回 → 点数与三角形数一致断言；② vtp 写读带 point scalars（自定义数组名 + 首尾值）round-trip 逐值断言；③ 析构计数类（继承 vtkObject）：vtkNew 出作用域计数 +1 断言、裸 new 不 Delete 计数不变记录（三种指针选型原则注释） |

**🤖 开始提示词**：
> `我要开始 VTK 清单项目「对象模型与文件 IO」（docs/vtk.md 项目 2）。约 80 行：① 球体写 STL/PLY/vtp 三格式再读回，点数/面数/标量数组 round-trip 断言；② 自定义 RefCountProbe 类（继承 vtkObject，静态析构计数器）演示 vtkNew 作用域析构 vs 裸 new 不 Delete；③ 同一 Pipeline 用 Update() 与 GetData() 对比按需执行行为。CMake find_package(VTK REQUIRED COMPONENTS COMMONCore IOGeometry IOXML)。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 3：PolyData 结构与标量颜色映射

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~90 行 |
| **核心知识点** | 手工构建 vtkPolyData（vtkPoints + vtkCellArray）、point scalars 数组、vtkLookupTable（Hue 蓝到红）、mapper 的 SetLookupTable/ScalarVisibility、vtkScalarBarActor 图例、标量越界 clamp 行为、RGB Points 表 |
| **技术栈** | VTK 9.7 基础模块 |
| **前置** | 项目 2 |
| **验收标准** | ① 手工构造螺旋线/参数曲面按高度标量着色：渲染 PNG 顶部区域像素 R>B、底部区域 B>R 断言（LUT 真起效）；② vtkScalarBarActor 加入后图例区域出现非背景像素断言；③ 两个越界标量渲染颜色与 LUT 端点色一致（RGB 距离 <30 断言，clamp 行为证据） |

**🤖 开始提示词**：
> `我要开始 VTK 清单项目「PolyData 结构与标量颜色映射」（docs/vtk.md 项目 3）。约 90 行：① 手工 vtkPoints+vtkCellArray 构造三维螺旋管（每点高度作标量）；② vtkLookupTable 蓝→红 + vtkScalarBarActor；③ 渲染 PNG 到 logs/ 并给 assert_colormap.cpp 按像素位置断言顶/底色相与越界 clamp 行为。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

## 🗂️ 第二阶段：过滤器与数据集（项目 4-6）

> **目标**：掌握科学可视化的核心武器库——等值面、切割裁剪、向量场 glyph、网格简化平滑；到这你能把一份数据加工成六种可视形态

### [ ] 项目 4：体数据与等值面 —— marching cubes

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~90 行 |
| **核心知识点** | vtkImageData 结构（dimensions/spacing/origin）、数学场程序化填充（隐式球 \|p\|-r）、vtkContourFilter 与 marching cubes 原理、多等值面、vtkMassProperties 表面积验证、spacing 对物理度量的影响 |
| **技术栈** | VTK 9.7 FiltersCore/FiltersGeneral |
| **前置** | 项目 3 |
| **验收标准** | ① 64³ 隐式球（索引半径 20）→ contour(0.5) → vtkMassProperties 表面积与解析值 4πr² 误差 <10% 断言 + 三角形数 >1000 断言；② 三个等值面 0.25/0.5/0.75 同窗三色渲染，三色区域像素均存在断言；③ spacing (1,1,1) → (0.5,0.5,0.5)：物理表面积比 ≈4 倍断言（spacing 参与几何计算的实证） |

**🤖 开始提示词**：
> `我要开始 VTK 清单项目「体数据与等值面 marching cubes」（docs/vtk.md 项目 4）。约 90 行：① 双层 for 手填 64³ vtkImageData 隐式球场；② vtkContourFilter 抽 3 个等值面三色同窗；③ assert_contour.cpp：vtkMassProperties 表面积 vs 4πr² 误差断言、spacing 减半表面积 ×4 断言、PNG 三色区域断言。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 5：切割、裁剪与向量场 glyph

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~100 行 |
| **核心知识点** | vtkCutter（切平面出线）vs vtkClipPolyData（隐式函数裁剪出面）本质区别、vtkPlane、程序化向量场（绕 z 轴刚体环流 v=ω×r）、vtkGlyph3D（箭头场，向量数组驱动）、采样点提取 |
| **技术栈** | VTK 9.7 FiltersCore/FiltersSources |
| **前置** | 项目 4 |
| **验收标准** | ① cutter z=0 切球：vtkFeatureEdges 提取轮廓线周长 ≈2πr 误差 <5% 断言；② clip 半空间：输出点数显著少于原球断言 + 输出仍是闭合曲面注释（cutter 出线/clip 出面对比记录）；③ glyph 输出向量数组取 3 个采样点与解析解 v=ω×r 逐分量误差 <5% 断言 + 箭头场渲染 PNG |

**🤖 开始提示词**：
> `我要开始 VTK 清单项目「切割裁剪与向量场 glyph」（docs/vtk.md 项目 5）。约 100 行：① vtkCutter 切球断言周长 ≈2πr；② vtkClipPolyData 半空间裁剪对比断言；③ 程序生成 z 向环流场（速度标量=模长）→ vtkGlyph3D 箭头渲染，assert_glyph.cpp 读回 glyph 输出向量数组 3 采样点 vs 解析解误差断言。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 6：网格处理流水线 —— decimate/smooth/normals

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~100 行 |
| **核心知识点** | vtkDecimatePro 网格抽稀与误差控制、vtkSmoothPolyDataFilter 拉普拉斯平滑、vtkPolyDataNormals 法向修复与一致性、vtkCleanPolyData 重复点合并、vtkFeatureEdges 特征边、视觉质量 vs 数据量的权衡 |
| **技术栈** | VTK 9.7 FiltersCore |
| **前置** | 项目 4 |
| **验收标准** | ① 高分辨率球（约 2 万面）DecimatePro 目标 10%：输出面数减少 ≥85% 断言 + 前后两张 PNG 非背景像素差异率 <5%（视觉无损断言）；② 平滑 50 迭代后相邻面法向平均夹角显著下降断言（遍历计算数值落盘）；③ vtkCleanPolyData 合并重复点数断言 + vtkFeatureEdges 提取的特征边数记录 |

**🤖 开始提示词**：
> `我要开始 VTK 清单项目「网格处理流水线」（docs/vtk.md 项目 6）。约 100 行：① 高分辨率球 decimate 90% + 前后渲染对比，assert_mesh.cpp 面数降幅与像素差异率双断言；② vtkSmoothPolyDataFilter 平滑前后法向夹角统计（程序内遍历计算）断言下降；③ clean 合并重复点 + feature edges 提取记录。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

## 🗂️ 第三阶段：交互与科学可视化深化（项目 7-9）

> **目标**：从静态出图到可交互、可体渲染、可出科研级插图的完整能力——offscreen 下一切交互都走编程触发，断言照旧全自动

### [ ] 项目 7：交互、拾取与观察者回调

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~100 行 |
| **核心知识点** | vtkRenderWindowInteractor 与 interactor style 体系、vtkCommand/观察者模式（AddObserver 回调）、三种 picker（vtkCellPicker/vtkPointPicker/vtkPropPicker）、世界坐标 ↔ 显示坐标（SetWorldPoint/WorldToDisplay）、与 Qt 信号槽机制对照（呼应 docs/qt.md 项目 2） |
| **技术栈** | VTK 9.7 基础模块 |
| **前置** | 项目 6 |
| **⚠️ 风险** | offscreen 无真实鼠标：全部交互走编程触发（picker->Pick(x,y,ren) 直接调用、style->OnMouseMove 手动派发），与真实交互等价性注释进踩坑 |
| **验收标准** | ① 物体中心世界坐标 → WorldToDisplay 得屏幕像素 → 三种 picker 各 Pick()：返回世界坐标两两距离 <1e-3 断言 + cell id ≥0 断言；② AddObserver(InteractionEvent) 回调计数器：手动派发交互事件后计数 ≥1 断言（观察者真挂上了）；③ 回调内改相机（简单轨道旋转）后渲染 PNG 与初始图不同断言（回调真实影响渲染状态） |

**🤖 开始提示词**：
> `我要开始 VTK 清单项目「交互拾取与观察者回调」（docs/vtk.md 项目 7）。约 100 行：① 三种 picker 对球体编程 Pick（先 WorldToDisplay 求屏幕坐标），assert_pick.cpp 断言世界坐标一致与 cell id；② vtkCallbackCommand 观察者挂 InteractionEvent 计数 + 回调内轨道旋转相机；③ 每步渲染 PNG 对比。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 8：体渲染与传递函数

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~110 行 |
| **核心知识点** | vtkVolume 与 vtkVolumeProperty、vtkPiecewiseFunction 不透明度传递函数与颜色传递函数、vtkFixedPointRayCastImageMapper（软件兜底）vs GPU mapper、体渲染 vs 等值面的适用场景、内外结构同时可见的半透明 |
| **技术栈** | VTK 9.7 RenderingVolume 模块 ✅ 探活存在（FixedPoint/GPU/Smart 三种 mapper 齐全） |
| **前置** | 项目 4 |
| **⚠️ 风险** | 无头/软件环境下 GPU ray cast 可能退化：断言一律不依赖 GPU 路径（fixed-point mapper 兜底），GPU 仅作耗时对比记录 |
| **验收标准** | ① 64³ 嵌套双球密度场体渲染 → PNG 中心区非背景像素断言 + 与项目 4 等值面渲染像素差异 >10%（两种渲染形态本质不同证据）；② 不透明度传递函数全 0 → PNG 全背景断言（传递函数真起效）；③ 改为「外壳透明内核不透明」→ 中心像素颜色变化断言 + 双 mapper 渲染耗时对比落盘 |

**🤖 开始提示词**：
> `我要开始 VTK 清单项目「体渲染与传递函数」（docs/vtk.md 项目 8）。约 110 行：① 程序生成嵌套双球密度场 64³；② vtkVolume + vtkVolumeProperty + 两套 PiecewiseFunction（全透明 / 外透内实）；③ fixed-point 与 GPU mapper 各渲染计时落盘；assert_volume.cpp 像素断言三条。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 9：多视图与科研出图要素

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~110 行 |
| **核心知识点** | renderer SetViewport 多视图布局（2×2：三视图 + 透视主视图）、每渲染器独立相机、vtkCubeAxesActor 数值轴、vtkOrientationMarkerWidget 姿态指示、标题/文字标注（vtkTextActor）、出图构图原则 |
| **技术栈** | VTK 9.7 基础 + Annotation 模块 |
| **前置** | 项目 7 |
| **验收标准** | ① 2×2 四视图渲染：四象限非背景像素占比各 >5% 且象限两两像素差异断言（各视图内容真的不同）；② CubeAxes + ScalarBar + 标题三处标注加入后对应区域出现非背景像素断言（齐全性检查）；③ OrientationMarker 左下角图标区域非背景断言 + 四视图 3000×2000 高分辨率版尺寸断言 |

**🤖 开始提示词**：
> `我要开始 VTK 清单项目「多视图与科研出图要素」（docs/vtk.md 项目 9）。约 110 行：① 一个 vtkRenderWindow 四 renderer 分 viewport（三正交视图 + 透视主视图）各配独立相机；② vtkCubeAxesActor/vtkScalarBarActor/vtkTextActor/vtkOrientationMarkerWidget 全挂；③ assert_views.cpp 按象限断言四条。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

## 🗂️ 第四阶段：出图与框架桥接（项目 10-12）

> **目标**：把前 9 个项目的能力组装成两个可复用成品——科研一键出图工具与 Qt 桌面三维查看器；双线（cpp/qt/vtk）在此交汇

### [ ] 项目 10：⛓️ 综合标量场探索器（管线集成点）

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~150 行 |
| **核心知识点** | 多峰数学场（Gauss 叠加）程序生成、等值面序列 + 切平面 + 颜色映射 + 拾取读值四能力组合、管线刷新与 Modified() 时机、串联项目 1-9 全部要点 |
| **技术栈** | VTK 9.7 基础 + Filters |
| **前置** | 项目 3、4、5、7 |
| **验收标准** | ① 场景脚本：3 等值面（三色）+ 切平面同窗渲染 → 三色区域 + 切面区域像素断言全过；② 切平面编程改 3 次（法向/原点变化）→ 三张 PNG 两两不同断言；③ picker 拾取等值面返回标量值与解析场值误差 <5% 断言 |

**🤖 开始提示词**：
> `我要开始 VTK 清单项目「综合标量场探索器」（docs/vtk.md 项目 10，管线集成点）。约 150 行：FieldExplorer 类封装——Gauss 多峰场生成、等值面三层、vtkCutter 切平面（setPlane 方法编程可调）、标量着色、picker 读值接口；main 里场景脚本依次执行验收三条并渲染 PNG 到 logs/；assert_explorer.cpp 复核断言。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 11：🏁 科研一键出图工具

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~160 行（含命令行批处理入口） |
| **核心知识点** | 高分辨率导出（SetSize 3000×2000）与预览图、vtkPDFExporter（libharu）/vtkSVGContextExporter 矢量导出、命令行参数化批处理、出图模板化（复用项目 9 视图布局 + 项目 3 颜色映射）——论文/报告直接可用的成品 |
| **技术栈** | VTK 9.7 IOExport 模块 ✅ 探活：vtkIOExportPDF / vtkIOExport（含 SVG）/ vtkIOExportGL2PS 全部在列（导出功能项目 11 开工实测） |
| **前置** | 项目 9、10 |
| **⚠️ 风险** | 模块存在 ≠ 导出功能可用：三 exporter 开工各跑一次小样例确认，仍保留「仅 PNG 降级」预案 |
| **验收标准** | ① 单次运行产出四件套：3000×2000 PNG + 600×400 预览 PNG + PDF + SVG，文件存在与尺寸断言；② 高分图与预览图非背景像素占比差 <5% 断言（缩放内容一致性）；③ 同一命令行跑 3 个输入（球/环面/嵌套球）→ 3×4 文件齐全 + 进程退出码 0 断言（批处理真成立） |

**🤖 开始提示词**：
> `我要开始 VTK 清单项目「科研一键出图工具」（docs/vtk.md 项目 11）。约 160 行：figure_tool.cpp 命令行程序（--input 内置形状名 --size 高宽 --out 目录）：复用 2×2 视图模板 + 颜色映射，输出高分 PNG/预览 PNG/PDF/SVG 四件套（vtkWindowToImageFilter + vtkPDFExporter + vtkSVGContextExporter，模块不存在时给 -DENABLE_SVG=OFF 降级路径）；assert_export.sh 批跑 3 输入断言 12 个文件齐全。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 12：🏁 Qt+VTK 桥接三维查看器

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~140 行（Qt 侧 + VTK 侧） |
| **核心知识点** | QVTKOpenGLNativeWidget 嵌入 Qt Widgets 窗口、vtkRenderWindow 与 Qt 事件循环集成、Qt 信号槽 ↔ vtkCommand 观察者双向桥、加载 STL 并交互——docs/qt.md 与本清单双线交汇的成品 |
| **技术栈** | brew VTK 9.7.2 + Qt6::Widgets + Qt6::Test；✅ 探活：vtkGUISupportQt/QtQuick/QtSQL 模块在列，QVTKOpenGLNativeWidget.h 存在（功能项目 12 开工实测） |
| **前置** | 本清单项目 1-9；**docs/qt.md 项目 1-5**（窗口/信号槽/事件/对话框） |
| **⚠️ 风险** | VTK 与 Qt 需同一 prefix：CMAKE_PREFIX_PATH 同时给 vtk 与 qt；模块功能开工先跑最小嵌入样例 |
| **验收标准** | ① Qt 窗口（菜单+工具栏+QVTKOpenGLNativeWidget）编程加载 STL → widget grab() PNG 含非背景像素断言（VTK 真渲染进了 Qt）；② 双向桥断言：Qt 按钮 clicked → vtkCommand 回调计数 +1；vtkCommand → 发 Qt 信号 → Qt 槽计数 +1；③ 编程 resize Qt 窗口 → vtkRenderWindow 大小同步变化断言 |

**🤖 开始提示词**：
> `我要开始 VTK 清单项目「Qt+VTK 桥接三维查看器」（docs/vtk.md 项目 12，双线交汇）。约 140 行：viewer_window.h/.cpp（QMainWindow + QVTKOpenGLNativeWidget + 菜单「打开 STL/重置相机」+ 工具栏按钮），VTK 侧 vtkSTLReader→mapper→actor，Qt 按钮 → vtkCommand 桥与 vtkCommand → Qt 信号反向桥各一处；test_viewer.cpp 用 QTest + offscreen 覆盖验收三条；CMake 同时 find_package(VTK) 与 Qt6。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

## 📅 周计划

| 周次 | 内容 | 项目数 |
|:---|:---|:---:|
| **第 1 周** | 项目 1-2（管线解剖 / 对象模型与 IO）| 2 |
| **第 2 周** | 项目 3-4（颜色映射 / 等值面 marching cubes）| 2 |
| **第 3 周** | 项目 5-6（切割裁剪 glyph / 网格处理流水线）| 2 |
| **第 4 周** | 项目 7-8（交互拾取 / 体渲染）| 2 |
| **第 5 周** | 项目 9-10（科研出图要素 / ⛓️ 场探索器）| 2 |
| **第 6 周** | 项目 11-12（🏁 一键出图 / 🏁 Qt 桥接查看器）| 2 |

## 🏆 里程碑

- [ ] **完成项目 1-3** → 管线过关：五级管线、对象模型、颜色映射徒手搭建
- [ ] **完成项目 4-6** → 过滤器功夫：等值面/切割/裁剪/glyph/网格处理组合拳，一份六形态
- [ ] **完成项目 7-9** → 科学可视化深化：编程化交互拾取、体渲染、科研插图要素齐备
- [ ] **完成项目 10-12** → 成品交付：场探索器 + 🏁 一键出图工具 + 🏁 Qt 三维查看器，作品集 +2

## 📝 每日日志

| 日期 | 项目 | 耗时 | 收获 | 踩坑 |
|:---|:---|:---:|:---|:---|
| | | | | |

## 🔧 环境配置

```bash
# 0. 已就绪（2026-11-11 实测）
#    Apple clang 21、cmake 4.4.4 ✅
#    VTK 9.7.2（brew install vtk）✅：依赖 qtbase/qtdeclarative（Qt6），与 qt.md 基线同源
#      GUISupportQt（QVTKOpenGLNativeWidget.h）、RenderingVolume、IOExportPDF/SVG/GL2PS 模块全部探活在列
# 1. 每项目统一构建模板（vtk/NN_xxx/ 下独立 CMake 工程）
#    cmake -B build -DCMAKE_PREFIX_PATH="$(brew --prefix vtk);$(brew --prefix qt)" && cmake --build build
#    无头验收：./build/app    # 程序内 SetOffScreenRendering(1)，无需环境变量
#    有头目检：build.sh 写 VTK_OFFSCREEN=on/off 开关，同一份代码两种模式
# 2. 与 qt.md 相同的两个坑（已验证过一次，别再踩）
#    brew 直连 ghcr 停滞 0 KB/s → HOMEBREW_BOTTLE_DOMAIN=https://mirrors.ustc.edu.cn/homebrew-bottles
#    裸 qmake 指向 anaconda Qt5 → 一律 CMAKE_PREFIX_PATH，不碰命令行 qmake
# 3. offscreen 验收要点（全清单统一约定）
#    背景色统一 0.1,0.2,0.3 深蓝：与「漏 Render 的黑图」「空场景白图」在像素统计上可区分
#    w2i 链路：SetInput(renderWindow) → Update() → vtkImageData 写 PNG
#    像素断言：读 PNG 统计非背景像素占比/分区颜色，断言阈值写进各项目验收标准
```

## ⚠️ 与已有清单的关系

| 已有清单 | 关系 |
|:---|:---|
| `docs/cpp.md`（C++ 核心概念与现代特性 27 项目） | **语言层互补，无重叠项目**：VTK 代码大量用智能指针/lambda/RAII——语言考点一律引用 cpp.md 对应项目不重复覆盖（如 vtkNew 引用计数原理 ↔ cpp.md 项目 5 手写 SharedPtr；lambda 回调 ↔ cpp.md 项目 13）。跳过项：C++ 语言面试题本清单不覆盖 |
| `docs/qt.md`（Qt Widgets 桌面应用实战 12 项目） | **框架层互补双线**：qt.md 是 GUI 框架线（控件/事件/文件），本清单是可视化框架线（管线/过滤器/渲染），除项目 12 外互不依赖。**交汇点 = 项目 12**（Qt+VTK 三维查看器）：需要 qt.md 项目 1-5 先行（窗口/信号槽/事件/对话框）+ 本清单项目 1-9，验收里专门有一条「双向桥断言」验证两套事件机制的桥接。跳过项：qt.md 的纯控件项目本清单不重复 |

## ⚠️ 能力实测结论表

| 能力 | 用在哪 | 实测结论 |
|:---|:---|:---|
| brew `vtk` 9.7.2 安装（arm64 bottle，25 依赖含 qtbase） | 全清单基线 | ✅ 2026-11-11 装好（USTC 镜像；qt 那次已装好大半依赖，本轮很快） |
| CMake find_package(VTK) + ${VTK_LIBRARIES} + vtk_module_autoinit | 全清单 | ✅ 探针实测配置+构建链接全过。⚠️ 9.7 API 注意：数据数组 GetPointer() 需显式索引参数（探针踩过一次，报错为「single argument 'valueIdx' was not specified」） |
| `SetOffScreenRendering(1)` + vtkWindowToImageFilter 出 PNG + 像素断言 | 全清单验收核心机制 | ✅ 探针 PASS：600×600 球体离屏渲染，非背景像素占比 24.9%，PNG 30KB 落盘，退出码 0 |
| brew vtk 含 GUISupportQt（QVTKOpenGLNativeWidget） | 项目 12 | ✅ 探活：vtkGUISupportQt/QtQuick/QtSQL 三模块在列，QVTKOpenGLNativeWidget.h 存在；嵌入功能项目 12 开工实测 |
| vtkPDFExporter / vtkSVGContextExporter / GL2PS | 项目 11 | ✅ 探活：vtkIOExportPDF / vtkIOExport / vtkIOExportGL2PS 模块全在列（比预期好——GL2PS 被 VTK 内置打包）；导出功能项目 11 开工各跑小样例实测 |
| RenderingVolume 体渲染模块 | 项目 8 | ✅ 探活：模块（VTK 9 名为 vtkRenderingVolume/…OpenGL）与 FixedPoint/GPU/Smart 三 mapper 头文件齐全 |
| 外部数据集下载 | 曾考虑 | ❌ 不依赖：全清单数据程序化生成（数学场/参数曲面/内置 Source），零下载；真实数据集仅选做自备 |
| anaconda 环境 | 无关 | ❌ 不使用 |
