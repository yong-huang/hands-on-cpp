# ⚡ C++ 核心概念与现代特性（11/14/17/20）27 小项目学习清单 · Todo List（面试备考线）

> 通过 27 个小项目（每项目 40-180 行代码 + 一组可复跑的验证断言）拿下 C++ 核心概念与 C++11/14/17/20 现代特性，面试概念题与手撕题全覆盖
> 本机可跑：Apple clang 21 + cmake + ASan，零云依赖、全免费（2026-11-11 实测 `-std=c++20` concepts/ranges/coroutine 全编译运行通过）
> 考点驱动型：每道高频真题对应一个可跑、可断言的项目，项目头部引用真题原文；项目 27 手写线程池终极串联（模板+完美转发+RAII+并发全用上）
> 起点设定：有其他语言经验（Python/Java/Go 等）——阶段一直接从 C++ 独有的内存与值语义切入，不重复讲变量、控制流等通用语法
> 动手产物放 `core/NN_短名/`，每项目一个独立目录、独立可编译
> 篇幅预算（用户 2026-11-11 拍板）：实验 README 适当超过 150 行没关系——优先保证例子与解释完整，不为凑行数删内容
> 预计周期：9 周（每天 1-1.5 小时）

## 🤖 AI 辅助提示词速查

| 场景 | 提示词 |
|:---|:---|
| **开始一个新项目** | `我要开始 C++ 清单项目「[名称]」（docs/cpp.md 项目 N）。请给我完整代码约 [行数] 行，放 core/NN_短名/ 独立可编译：clang++ -std=c++20 -Wall -Wextra -fsanitize=address（并发加 -pthread）。要点：[项目信息表要点]。附验收命令与断言。只输出代码。` |
| **排障** | `core/NN 项目编译/运行出现 [现象]，报错：[粘贴]。环境：macOS arm64 + Apple clang 21（-std=c++20，ASan）。请分析根因并给最小修复。` |
| **面试官追问模拟（本清单特色）** | `我完成了项目 N（代码在 core/NN）。请扮演 C++ 面试官，针对本项目「覆盖面试题」连续追问 5 个递进问题（概念 → 底层原理 → 变体陷阱），我逐个作答后你给评分与纠偏。` |
| **手撕白板模拟** | `请出「手写 [XX]」白板题，限时 30 分钟。我写完后你从正确性 / 边界条件 / 异常安全 / 并发安全四个维度 review，逐条列出问题。` |

## 🎯 高频考点 → 项目速查表

| 考点类别 | 高频真题关键词 | 对应项目 |
|:---|:---|:---|
| 编译与链接 | 四阶段、static、inline、ODR、符号表 | 1 |
| 指针引用与 const | 指针 vs 引用、const 组合、野指针 | 2 |
| 内存管理 | 内存分区、new/malloc、泄漏、placement new | 3 |
| 拷贝控制 | 深浅拷贝、三法则、自赋值 | 4 |
| 智能指针 | RAII、四种智能指针、循环引用 | 5 |
| 移动语义 | Rule of Five、noexcept 与扩容、移动后状态 | 6、11、12 |
| 虚函数与多态 | vtable、虚析构、纯虚函数、构造中调虚 | 7 |
| 继承体系 | 多重继承、菱形继承、虚继承、空类 sizeof | 8 |
| 函数与运算符 | 重载/重写/隐藏、operator<<、前置后置 ++ | 9 |
| 类型转换 | 四种 cast、RTTI、bad_cast | 10 |
| lambda 与闭包 | 闭包本质、捕获陷阱、std::function | 13 |
| 语言关键字包 | auto/decltype/constexpr/nullptr/enum class | 14 |
| 模板基础 | 实例化、全特化偏特化、非类型参数 | 15 |
| 可变参数模板 | 参数包、折叠表达式、emplace 原理 | 16 |
| 编译期技巧 | SFINAE、enable_if、if constexpr、void_t | 17 |
| C++20 约束 | concepts、requires 表达式 | 18 |
| vector | 扩容倍数、迭代器失效、reserve/resize | 19 |
| 关联容器 | 红黑树、哈希冲突、rehash、自定义 key | 20 |
| string | SSO、c_str 悬空、string_view | 21 |
| C++17 实用件 | optional/variant/any、结构化绑定 | 22 |
| C++20 进阶 | ranges 惰性、协程生成器 | 23 |
| 线程与锁 | 死锁四条件、lock_guard/unique_lock/scoped_lock | 24 |
| atomic 与内存序 | memory_order、volatile 误区、CAS | 25 |
| 异步与单例 | future/promise/async、DCLP、magic static | 26 |
| 手撕代码题 | 手写线程池 / string / shared_ptr | 27（另有 4、5、15 可当手撕素材） |

## 📊 总进度

进度：░░░░░░░░░░░░░░░░░░░░ 0/27 (0%)

| 阶段 | 项目数 | 已完成 |
|:---|:---:|:---:|
| 第一阶段：地基 —— 内存与值语义 | 5 | 0 |
| 第二阶段：类与对象模型 | 5 | 0 |
| 第三阶段：现代 C++ 语言特性（11/14） | 4 | 0 |
| 第四阶段：模板与泛型 | 4 | 0 |
| 第五阶段：STL 深挖与 C++17/20 | 5 | 0 |
| 第六阶段：并发编程与终极串联 | 4 | 0 |
| **合计** | **27** | **0** |

---

## 🗂️ 第一阶段：地基 —— 内存与值语义（项目 1-5）

> **目标**：补齐 C++ 区别于托管语言（Python/Java/Go）的根基——编译模型、指针与内存、拷贝语义；这是所有后续考点与面试第一轮的基础盘

### [ ] 项目 1：编译链接全流程 —— 从 .cpp 到可执行文件

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~40 行（多文件程序）+ 一份 build.sh |
| **核心知识点** | 预处理/编译/汇编/链接四阶段、声明与定义分离、ODR、static/extern/inline、undefined symbol / duplicate symbol |
| **覆盖面试题** | 「从源码到可执行文件经历哪几个阶段，各做什么」「static 关键字的用法」「头文件里为什么一般不放定义」「#pragma once 和 include guard」「inline 和宏的区别」「extern "C" 是干什么的」 |
| **技术栈** | clang++ -E/-S/-c、nm、otool、lldb（macOS 无 gdb）✅ 2026-11-11 实测可用 |
| **验收标准** | ① build.sh 用一条命令跑完四阶段并保留 .i/.s/.o 中间产物；② 故意制造 undefined symbol 与 duplicate symbol 两类链接错误并保存报错原文；③ 用 nm 证明 static 函数不出现在 .o 符号表而 extern 变量出现 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「编译链接全流程」（docs/cpp.md 项目 1）。写一个多文件程序（math_utils.h / math_utils.cpp / main.cpp，含 static 函数、extern 全局变量、inline 函数）约 40 行，另给 build.sh：依次 clang++ -E/-S/-c 完成四阶段并保留中间产物；再各用一次故意改错演示 undefined symbol 与 duplicate symbol 链接错误；最后用 nm 对比各 .o 符号表。环境：macOS arm64 + Apple clang 21，-std=c++20。只输出代码与脚本。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 2：指针、引用与 const 语义

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~80 行 |
| **核心知识点** | 指针 vs 引用三大区别、const 指针矩阵（const int* / int* const / constexpr）、指针算术与数组退化、野指针/悬空指针、传值/传指针/传引用选型 |
| **覆盖面试题** | 「指针和引用的区别」「const int* p、int* const p、const int* const p 分别什么含义」「什么是野指针，怎么避免」「数组名和指针的区别（sizeof/退化）」「函数传参三种方式怎么选」 |
| **技术栈** | clang++ 基线 + static_assert / type traits |
| **验收标准** | ① const_readonly.cpp：每种试图穿透 const 修改的写法都编译期报错（逐行放开编译记录）；② static_assert 断言数组传参退化（sizeof 差异）与 `int[5]`→`int*`；③ 指针算术实验输出：`int*`/`double*`/结构体指针各递增 1 的实际偏移（打印 sizeof 差异） |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「指针、引用与 const 语义」（docs/cpp.md 项目 2）。写约 80 行分三个文件：① const_readonly.cpp 演示 const 指针矩阵（每种违规修改被注释、旁注报错原因）；② decay.cpp 用 static_assert + std::is_array/is_pointer 断言数组退化行为；③ arith.cpp 打印 int*/double*/struct* 递增 1 的地址偏移。编译命令 clang++ -std=c++20 -Wall -Wextra。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 3：内存分区与动态内存 —— new/delete vs malloc/free

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~90 行 |
| **核心知识点** | 五大内存分区（栈/堆/全局静态/常量/代码区）、new 与 malloc 三大区别（类型安全/调构造/失败抛异常）、new[] 与 delete[] 配对、placement new、内存泄漏检测 |
| **覆盖面试题** | 「程序的内存如何分区，各存什么」「new 和 malloc 的区别」「delete 和 delete[] 混用会怎样」「什么是 placement new，为什么构造和析构要手动配对」「栈和堆的区别（大小/速度/生命周期）」「内存泄漏怎么排查」 |
| **技术栈** | ASan（`-fsanitize=address`）✅ 实测（配对错误/越界可抓）；⚠️ 实测调整：macOS 无 LSan，**泄漏检测不能走 ASan**——用"构造/析构计数断言"（泄漏的定义本身）；valgrind 亦不可用 |
| **验收标准** | ① 一条程序打印栈/堆/全局/常量/代码五区变量地址，输出按地址区间正确归区；② 泄漏版：new 不 delete 由构造/析构计数断言捕获（构造>析构），delete[] 写成 delete 被 ASan 报 "attempting free on address not malloc()-ed"，修复版零报告退出；③ placement new 在预分配 buffer 上构造并手动调用析构，断言对象行为正常 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「内存分区与动态内存」（docs/cpp.md 项目 3）。约 90 行：① regions.cpp 打印五类变量地址并归区注释；② leak_demo.cpp 含两处故意泄漏（new 不释放、delete[] 误写 delete），旁边给修复版；③ placement.cpp 演示 placement new + 手动析构。编译带 -fsanitize=address。附验收命令（含故意触发 ASan 报告的预期输出说明）。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 4：拷贝控制三法则 —— 手写 MyString

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~120 行 |
| **核心知识点** | 深拷贝 vs 浅拷贝、Rule of Three、拷贝构造参数为什么必须是引用、operator= 自赋值检查、析构释放资源 |
| **覆盖面试题** | 「深拷贝和浅拷贝的区别，浅拷贝会引发什么问题」「拷贝构造函数参数为什么必须是引用」「赋值运算符为什么要处理自赋值」「什么时候必须自己写拷贝构造（三法则）」「如果类里有 char* 成员，默认拷贝会发生什么」 |
| **技术栈** | ASan |
| **前置** | 项目 3 |
| **验收标准** | ① BadString（浅拷贝版）触发 ASan double-free 或 heap-use-after-free，保存报告；② MyString 自测全过：拷贝后两对象修改互不影响、自赋值安全、函数传值/返回析构无泄漏（ASan 干净退出）；③ static_assert(sizeof(MyString) 与成员一致) + 一条 valgrind 不可用的备注记录 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「拷贝控制三法则：手写 MyString」（docs/cpp.md 项目 4）。约 120 行：① bad_string.cpp（浅拷贝 char* 直赋值版）故意触发 double-free 供 ASan 捕获；② my_string.h/.cpp 完整实现三法则（拷贝构造传 const 引用、operator= 含自赋值检查、析构 delete[]）；③ test_my_string.cpp 覆盖拷贝互不影响、自赋值、函数传值、容器存放等断言。clang++ -std=c++20 -fsanitize=address。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 5：RAII 与智能指针 —— 手写 SharedPtr

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~150 行 |
| **核心知识点** | RAII 思想、unique_ptr 零开销与不可拷贝、shared_ptr 引用计数与控制块、weak_ptr 打破循环引用、enable_shared_from_this、shared_ptr 线程安全边界 |
| **覆盖面试题** | 「什么是 RAII」「四种智能指针的区别与使用场景」「shared_ptr 循环引用怎么产生、怎么解决」「shared_ptr 的引用计数是原子的吗？指向的对象本身线程安全吗」「unique_ptr 为什么不能拷贝」「make_shared 和 new + shared_ptr 的区别（一次分配）」 |
| **技术栈** | ASan |
| **前置** | 项目 4 |
| **验收标准** | ① MySharedPtr 自测 5 条断言：构造/拷贝/赋值/移动/析构下 use_count 全程正确；② 循环引用场景 ASan 报泄漏 → 换 weak_ptr 后零泄漏（两版对比记录）；③ unique_ptr 尝试拷贝编译报错、移动后置空断言通过 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「RAII 与智能指针：手写 SharedPtr」（docs/cpp.md 项目 5）。约 150 行：① my_shared_ptr.h 手写简化版（引用计数 int*、拷贝/移动/析构、use_count/get/operator*）；② loop.cpp 构造 A↔B 循环引用（shared_ptr 版泄漏 vs weak_ptr 版干净）；③ test_smart.cpp 断言计数轨迹 + unique_ptr 移动语义演示。clang++ -std=c++20 -fsanitize=address。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

## 🗂️ 第二阶段：类与对象模型（项目 6-10）

> **目标**：讲清 C++ 面试区分度最大的部分——多态的底层实现与对象内存布局；到这里你能徒手画出 vtable 和继承对象布局图

### [ ] 项目 6：Rule of Five —— 给 MyString 插上移动的翅膀

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~120 行 |
| **核心知识点** | 移动构造/移动赋值、=default 与 =delete、noexcept 与 vector 扩容的关系、Rule of Five / Rule of Zero、移动后"有效但未指定"状态 |
| **覆盖面试题** | 「移动语义解决什么问题」「std::move 做了什么，移动后原对象什么状态」「移动构造为什么必须 noexcept（不写会怎样）」「六个特殊成员函数什么时候编译器生成/删除」「Rule of Zero 是什么」 |
| **技术栈** | ASan |
| **前置** | 项目 4 |
| **验收标准** | ① MyString 加拷贝/移动计数器：vector 扩容时 noexcept 移动版走移动构造，去掉 noexcept 后同代码退化为拷贝——两版计数差实测并记录数据；② 「定义了拷贝构造就抑制隐式移动」编译实验记录；③ 移动后对象置空断言 + 二次使用不崩溃 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「Rule of Five：给 MyString 加移动语义」（docs/cpp.md 项目 6）。在项目 4 MyString 基础上加移动构造/移动赋值（noexcept）与拷贝/移动静态计数器，约 120 行：① 完整 Rule of Five 实现 + Rule of Zero 对比类；② realloc_demo.cpp：vector<MyString> push_back 触发扩容，打印 noexcept 有/无两版的拷贝 vs 移动计数对比。clang++ -std=c++20 -fsanitize=address。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 7：虚函数机制与对象内存布局 —— 解剖 vtable

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~110 行 |
| **核心知识点** | vptr/vtable、动态绑定调用链路、虚析构函数必要性、纯虚函数与抽象类、构造/析构中调用虚函数的降级、vtable 每类一份 vs vptr 每对象一个 |
| **覆盖面试题** | 「虚函数的实现原理」「为什么基类析构函数要声明为 virtual，不设会怎样」「vtable 存在哪，一个类几份、一个对象几个 vptr」「构造函数里调用虚函数会怎样」「纯虚函数可以有函数体吗」「含虚函数的类 sizeof 变化」 |
| **技术栈** | ASan；打印法解剖（`*(void**)obj`），反汇编选做 |
| **前置** | 项目 6 |
| **验收标准** | ① 打印两个派生类对象的 vptr 地址与 vtable 前几项函数指针，与各自 override 函数地址对上（输出+注释）；② delete 基类指针指向派生类：无虚析构版析构计数断言（~DerivedDtor 一次没跑、Derived 堆资源泄漏）→ 加 virtual 后析构链完整（⚠️ 实测口径：macOS 无 LSan，泄漏检测用析构计数，同项目 3/5）；③ static_assert：空类 1 → 加一个虚函数 8 → 再加虚函数仍 8（vptr 只有一个） |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「解剖 vtable」（docs/cpp.md 项目 7）。约 110 行：① vtable_dump.cpp：Base 有 virtual f/g，Derived1/Derived2 各自 override，打印各对象 vptr、vtable 前 2 项函数地址并与 &Derived::f 等地址对照；② dtor.cpp 无虚析构 vs 有虚析构两版 delete-through-base；③ sizeof 断言（空类/1 个虚/2 个虚）。clang++ -std=c++20 -fsanitize=address。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 8：继承体系 —— 多重继承与菱形继承

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~100 行 |
| **核心知识点** | 多重继承的 this 偏移与指针调整、菱形继承数据二义性、虚继承原理（虚基表/共享基类子对象）、空类 sizeof=1 与空基类优化 |
| **覆盖面试题** | 「多重继承有什么问题」「菱形继承的数据二义性怎么解决」「虚继承的原理与内存布局变化」「C++ 空类 sizeof 是几？为什么是 1 而不是 0」「把派生类指针转成第二个基类指针，地址会变吗」 |
| **技术栈** | clang++ 基线 |
| **前置** | 项目 7 |
| **验收标准** | ① 打印菱形继承非虚版（B/C 各含一份 A，D 的 a_member 出现两份、sizeof 记录）与虚继承版（仅一份 A、sizeof 对比记录）；② 多重继承下 Derived*→Base2* 的地址偏移实测打印（地址确实不同）；③ 空类 sizeof==1 与空基类优化（EBO）前后 sizeof 对比断言 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「菱形继承与虚继承」（docs/cpp.md 项目 8）。约 100 行：① diamond.cpp：A→B/C→D 非虚继承版打印两个 A 子对象地址与 sizeof，改 virtual 后对比；② offset.cpp 多重继承 Base1/Base2→Derived，打印各基类指针地址偏移；③ ebo.cpp 空类 sizeof 与 EBO 压缩对比断言。clang++ -std=c++20。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 9：重载/重写/隐藏 + 运算符重载

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~120 行 |
| **核心知识点** | overload/override/name hiding 三者辨析、override/final 关键字、可重载与不可重载运算符清单、成员 vs 非成员（operator<<）、前置/后置 ++ 区分、拷贝省略（RVO）现象 |
| **覆盖面试题** | 「重载、重写、隐藏的区别（各自的场景与绑定时机）」「哪些运算符不能重载」「operator<< 为什么一般写成自由函数」「前置 ++ 和后置 ++ 怎么区分重载，后置为什么传 int」「override 关键字解决什么问题」「什么是 RVO/C++17 强制拷贝省略」 |
| **技术栈** | clang++ 基线 |
| **前置** | 项目 7 |
| **验收标准** | ① 三合一对照程序：同名字函数在三种机制下的调用结果各不相同（运行输出+注释标明是哪种）；② Matrix 类（operator+/*、operator[]、前置/后置 ++、operator<<）全部单测断言通过；③ 尝试重载 `.`/`?:`/`::`/`sizeof` 逐个编译报错并记录（至少 2 个） |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「重载/重写/隐藏与运算符重载」（docs/cpp.md 项目 9）。约 120 行：① trio.cpp 同名函数三种机制对照（含基类非虚函数被子类遮蔽的隐藏陷阱）；② matrix.h/.cpp 完整运算符重载（+、*、[]、前置/后置++、<< 自由函数、override/final 示例）；③ illegal.cpp 尝试重载不可重载运算符的报错记录。clang++ -std=c++20。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 10：四种类型转换与 RTTI

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~100 行 |
| **核心知识点** | static_cast/dynamic_cast/const_cast/reinterpret_cast 各自适用面、dynamic_cast 依赖 RTTI/vtable、bad_cast 异常、隐式转换危险与 explicit、C 风格转换为什么禁用 |
| **覆盖面试题** | 「四种 cast 的区别与使用场景」「dynamic_cast 失败时指针和引用的行为有什么不同」「为什么 dynamic_cast 要求基类至少有一个虚函数」「const_cast 什么时候用，改真 const 会怎样」「C 风格 (T)x 和 C++ 四种 cast 的区别」 |
| **技术栈** | ASan |
| **前置** | 项目 7 |
| **验收标准** | ① 同一继承树上三类转换全实测：安全 downcast 成功、错误 downcast 指针版返回 nullptr、引用版抛 std::bad_cast（两种路径都捕获验证）；② 把基类虚函数删光后 dynamic_cast 编译失败的记录；③ const_cast 修改真 const 对象的 UB 现象记录（只观察不提倡） |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「四种类型转换与 RTTI」（docs/cpp.md 项目 10）。约 100 行：① casts.cpp 四种 cast 各一场景（upcast/downcast/去 const/指针位重解释），dynamic_cast 覆盖指针版 nullptr 与引用版 bad_cast 两条失败路径；② no_virtual.cpp 删虚函数后 dynamic_cast 编译失败记录；③ const_ub.cpp const_cast 改真 const 观察。clang++ -std=c++20 -fsanitize=address。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

## 🗂️ 第三阶段：现代 C++ 语言特性（11/14）（项目 11-14）

> **目标**：拿下现代 C++ 面试的核心增量——移动语义全家桶与语言关键字包；这是「会不会现代 C++」的分水岭

### [ ] 项目 11：值类别与 std::move 的本质

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~80 行 |
| **核心知识点** | lvalue/xvalue/prvalue 三类、右值引用绑定规则、std::move = static_cast<T&&>（不移动任何东西）、移动后状态、成员函数 ref-qualifier（& / && 限定） |
| **覆盖面试题** | 「左值和右值的本质区别（能否取地址、是否具名）」「std::move 的实现（一行代码写出来）」「什么是 xvalue（将亡值）」「右值引用变量本身是左值还是右值」「i++ 和 ++i 哪个是右值」 |
| **技术栈** | clang++ 基线 |
| **前置** | 项目 6 |
| **验收标准** | ① f(T&) / f(const T&) / f(T&&) 三重载：10 组表达式（字面量、变量、move(x)、函数返回值、x+y 等）先写预测再编译验证，10/10 命中（表格记录）；② 手写 my_move 一行实现，static_assert 验证类型与 std::move 一致；③ 对右值引用变量再取 move 的绑定结果实验（证明「具名即是左值」） |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「值类别与 std::move 本质」（docs/cpp.md 项目 11）。约 80 行：① overloads.cpp f(T&)/f(const T&)/f(T&&) 三重载 + 10 组绑定实验（每组旁注预测理由）；② my_move.h 手写 remove_reference + static_cast<T&&> 一行版并 static_assert 对照 std::move；③ named_rref.cpp 证明具名右值引用是左值。clang++ -std=c++20。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 12：完美转发与引用折叠 —— 手写 make_unique 风格工厂

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~100 行 |
| **核心知识点** | 万能引用（转发引用）与普通右值引用的判别、引用折叠四规则（& &→&、& &&→&、&& &→&、&& &&→&&）、std::forward 语义、emplace_back 原理、漏写 forward 的退化 |
| **覆盖面试题** | 「什么是万能引用（转发引用），和普通右值引用怎么区分（类型推导才成立）」「std::forward 和 std::move 的本质区别」「引用折叠四种组合的结果」「emplace_back 为什么比 push_back 少一次构造」「T&& 在 T=左值引用时折叠成什么」 |
| **技术栈** | clang++ 基线 |
| **前置** | 项目 11 |
| **验收标准** | ① 手写 my_make_unique<T>(args...) 与 invoke(F&&, Args&&...) 包装器：用带拷贝/移动计数的类型断言「原地构造一次、零多余拷贝」；② 漏写 std::forward 的反例实测：同调用场景拷贝计数上升（数据对比记录）；③ 三行注释写出引用折叠四规则并用 static_assert 各验证一条 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「完美转发与引用折叠」（docs/cpp.md 项目 12）。约 100 行：① factory.h 手写 my_make_unique<T>(args...) 与 invoke(F&& f, Args&&... args)（完整 std::forward 转发）；② counter.h 带拷贝/移动计数器类型；③ demo.cpp 正确转发 vs 漏 forward 两种调用计数对比 + 引用折叠 static_assert。clang++ -std=c++20。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 13：lambda、闭包与可调用对象

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~110 行 |
| **核心知识点** | lambda = 编译器生成的闭包类（operator() 成员）、按值/按引用/this/初始化捕获（C++14）、mutable、悬空引用陷阱、std::function 类型擦除、无捕获 lambda 转函数指针、泛型 lambda |
| **覆盖面试题** | 「lambda 的本质是什么，编译器怎么处理它」「按值捕获和按引用捕获的区别与风险」「lambda 捕获 this 的悬空场景」「std::function 的实现原理（类型擦除）」「无捕获 lambda 能转成函数指针吗」「C++14 列一张新特性清单」 |
| **技术栈** | clang++ 基线 |
| **前置** | 项目 12 |
| **验收标准** | ① 手写与某 lambda 完全等价的闭包类（值捕获版 + mutable 版），行为断言一致（同一输入同输出、计数同步）；② 返回捕获局部引用的 lambda → ASan 捕获 use-after-free → 初始化捕获 `[v = std::move(v)]` 修复（两版记录）；③ std::function 分别包装 lambda/函数指针/仿函数三者的调用一致性断言 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「lambda、闭包与可调用对象」（docs/cpp.md 项目 13）。约 110 行：① closure.cpp 某 lambda 与手写等价闭包类并排对比（含 mutable）；② dangling.cpp 返回捕获局部引用的 lambda 触发 ASan，再给初始化捕获修复版；③ callable.cpp std::function 包装三种可调用对象统一调用断言。clang++ -std=c++20 -fsanitize=address。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 14：现代语言特性包 —— auto/decltype/constexpr/nullptr/enum class

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~120 行 |
| **核心知识点** | auto 推导规则（模板推导同款：去引用去顶层 const）、decltype 与 decltype((x))、const vs constexpr vs consteval、C++14 返回值推导与泛型 lambda、enum class、nullptr、类内成员初始化、range-based for |
| **覆盖面试题** | 「auto 的推导规则，什么时候丢引用和顶层 const」「decltype(x) 和 decltype((x)) 的区别」「const 和 constexpr 的区别」「C++11 nullptr 和 NULL 的区别，为什么需要 nullptr」「enum class 相比 enum 的好处」「口述 C++11 十大新特性」 |
| **技术栈** | clang++ 基线；⚠️ consteval 需 -std=c++20（本清单基线已满足） |
| **前置** | 项目 11 |
| **验收标准** | ① 12 组 auto/decltype 推导题：先手写预测答案，再用 static_assert + is_same 全部验证（预测对照表记录）；② constexpr 编译期 fib(20) 用作数组大小/模板实参，证明编译期完成（改递归为非 constexpr 则编译失败，记录）；③ C++11/14 特性 mini 演示合集（enum class、nullptr、类内初始化、range-for、泛型 lambda）编译运行全过 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「现代语言特性包」（docs/cpp.md 项目 14）。约 120 行：① deduction.cpp 12 组 auto/decltype 推导题 + static_assert 验证（含 decltype((x)) 加引用的经典题）；② constexpr.cpp 编译期 fib（结果用于数组大小与模板参数）；③ misc.cpp enum class/nullptr/类内初始化/range-for/泛型 lambda 各一例。clang++ -std=c++20。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

## 🗂️ 第四阶段：模板与泛型（项目 15-18）

> **目标**：读懂标准库源码必备的模板功夫——从手写容器模板到 concepts，这是 C++ 面试进阶的分水岭

### [ ] 项目 15：模板基础与特化 —— 手写 Stack&lt;T&gt;

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~130 行 |
| **核心知识点** | 函数模板/类模板、实例化时机与两阶段查找、全特化与偏特化、非类型模板参数、模板为何放头文件、extern template 显式实例化 |
| **覆盖面试题** | 「模板什么时候实例化（编译期还是链接期）」「全特化和偏特化的区别」「模板为什么必须定义在头文件」「非类型模板参数有哪些限制」「模板函数和重载函数的匹配顺序」 |
| **技术栈** | clang++ 基线 |
| **前置** | 项目 9 |
| **验收标准** | ① Stack<T>（vector 底）push/pop/top/empty/size 全部单测通过（int/string/自定义类三类型实例化）；② Stack<bool> 全特化位压缩：断言其 sizeof 显著小于朴素 vector<bool> 逐 bool 存储的实现（存 100 位实测字节数记录）；③ 模板实现放 .cpp 的链接错误复现 + extern template 或「定义进头文件」修复（记录） |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「模板基础与特化：手写 Stack」（docs/cpp.md 项目 15）。约 130 行：① stack.h 泛型 Stack<T>（vector 底、完整五件套接口）；② stack_bool.h 全特化 Stack<bool> 位压缩（uint64 底）；③ test_stack.cpp 三类型实例化单测 + sizeof 断言；④ cpp_split/ 目录演示模板定义放 .cpp 的 undefined reference 报错与修复。clang++ -std=c++20。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 16：可变参数模板与折叠表达式（C++17）

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~100 行 |
| **核心知识点** | 参数包与展开、递归展开与终止函数、C++17 折叠表达式四种形态、sizeof...、variadic emplace 原理（串联项目 12 完美转发） |
| **覆盖面试题** | 「可变参数模板的参数包怎么展开」「C++17 折叠表达式的四种写法」「(args + ...) 和 (args + ... + 0) 的区别（空包是否合法）」「用模板写一个打印所有参数的 print」「emplace_back 的参数是怎么转发到构造函数的」 |
| **技术栈** | clang++ 基线 |
| **前置** | 项目 15 |
| **验收标准** | ① sum(...) 递归版与折叠版对 5 组输入（含空包）结果一致断言——空包折叠版用 `+0` 形式处理；② variadic print 递归终止版与 C++17 折叠版输出逐字符一致；③ 手写 construct<T>(args...) 原地构造（结合完美转发），计数器断言零拷贝 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「可变参数模板与折叠表达式」（docs/cpp.md 项目 16）。约 100 行：① sum.cpp 递归展开版 sum + C++17 折叠版 sum（含空包处理）；② print.cpp 递归终止版 print_all + 折叠版 print_all；③ construct.h 手写 construct<T>(args...) 完美转发原地构造 + 计数断言。clang++ -std=c++20。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 17：SFINAE、type traits 与 if constexpr

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~110 行 |
| **核心知识点** | SFINAE 原理（替换失败不是错误）、enable_if、std::void_t 成员检测、常用 type traits、C++17 if constexpr、tag dispatch |
| **覆盖面试题** | 「SFINAE 是什么，全称和原理」「enable_if 如何实现按条件启用重载」「if constexpr 和普通 if 的本质区别（未选中分支不编译）」「怎么检测一个类有没有 serialize 方法」「std::void_t 为什么能检测成员」 |
| **技术栈** | clang++ 基线 |
| **前置** | 项目 15 |
| **验收标准** | ① has_serialize<T>（void_t 检测版）对 3 个类型 static_assert 判定全部正确；② 同一算法 SFINAE 版与 if constexpr 版行为一致；给「未选中分支含非法代码」场景：if constexpr 版直接过编译、普通 if 版报错（编译实验记录）；③ enable_if 限定仅算术类型可调用——传 string 编译报错记录 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「SFINAE 与 if constexpr」（docs/cpp.md 项目 17）。约 110 行：① detect.h 用 std::void_t 实现 has_serialize<T>；② algo_sfinae.cpp enable_if 版 vs algo_cpp17.cpp if constexpr 版同一分流逻辑（含未选中分支非法代码对比）；③ only_number.cpp enable_if 限定算术类型。clang++ -std=c++20。附验收命令与三处编译实验说明。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 18：C++20 Concepts —— 给模板装上约束

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~100 行 |
| **核心知识点** | concept 定义与 requires 子句、requires 表达式（嵌套要求/类型要求）、标准 concepts（integral/same_as/ranges::range）、abbreviated 模板语法（void f(auto x)）、concepts vs SFINAE 的报错体验 |
| **覆盖面试题** | 「C++20 concepts 解决什么问题」「requires 子句和 requires 表达式怎么区分」「concepts 相比 SFINAE 的优势（报错可读/语义明确/可组合）」「自定义一个 concept：要求类型有 size() 和 begin()」「C++20 列一张新特性清单」 |
| **技术栈** | ✅ 2026-11-11 实测：concepts/ranges 在本机 clang 21 编译运行通过 |
| **前置** | 项目 17 |
| **验收标准** | ① 用 concepts 重写项目 17 的算术约束：违规类型报错信息直指约束失败（与 SFINAE 版报错对比保存）；② 自定义 HasSizeAndBegin concept：vector/string 通过、int 拒绝（static_assert 双向验证）；③ requires 表达式检测成员函数与嵌套要求的自定义 concept 各一个并测试 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「C++20 Concepts」（docs/cpp.md 项目 18）。约 100 行：① concepts.h 自定义 HasSizeAndBegin、IsNumber 等 concept（requires 表达式含嵌套要求）；② constrained.cpp 用 concept 重写算术约束版 max/add（违规类型各留一行注释标明报错）；③ auto_syntax.cpp abbreviated 模板语法示例。clang++ -std=c++20。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

## 🗂️ 第五阶段：STL 深挖与 C++17/20（项目 19-23）

> **目标**：容器底层实现与高频新特性——面试白板题与追问的集中区；到这里你能讲清每个容器的内存布局

### [ ] 项目 19：vector 深挖 —— 扩容与迭代器失效

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~120 行 |
| **核心知识点** | 扩容策略与倍数实测、扩容时 move vs copy（noexcept 的作用，呼应项目 6）、迭代器失效规则、reserve/resize/shrink_to_fit、remove-erase 惯用法、vector<bool> 的坑 |
| **覆盖面试题** | 「vector 扩容机制，倍数为什么是 1.5 或 2」「扩容时元素是拷贝还是移动（取决于什么）」「vector 迭代器什么时候失效」「reserve 和 resize 的区别」「删除 vector 中所有偶数的正确写法」「vector<bool> 为什么不是标准容器」 |
| **技术栈** | 计数实验用 ASan；扩容实测去 ASan 用 -O2（避免失真） |
| **前置** | 项目 6、9 |
| **⚠️ 风险** | 基准数字只在本机 libc++ 成立，面试时说「实测 2 倍，标准只保证均摊 O(1)」 |
| **验收标准** | ① 打印连续 push_back 的 capacity 增长序列，实测本机倍数并记录（对照 STL 声明）；② 带计数器元素：noexcept 移动版 vs 非 noexcept 版扩容计数对比（有数据、结论同项目 6 互相印证）；③ 迭代器失效三场景实测（扩容/insert/erase）+ remove-erase 删除偶数断言通过 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「vector 深挖：扩容与迭代器失效」（docs/cpp.md 项目 19）。约 120 行：① growth.cpp 打印 capacity 增长序列实测倍数；② move_or_copy.cpp 带拷贝/移动计数元素在扩容时的两种计数（noexcept 有/无）；③ invalid.cpp 三种迭代器失效场景演示 + remove-erase 正确删除偶数断言。clang++ -std=c++20，计数实验带 -fsanitize=address、增长实测用 -O2。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 20：关联容器 —— map 红黑树 vs unordered_map 哈希

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~130 行 |
| **核心知识点** | map/set 红黑树（为何不用 AVL）、unordered_map 桶+链地址法、负载因子与 rehash、自定义 key 两种要求（operator< vs hash+equal）、有序遍历与复杂度对比 |
| **覆盖面试题** | 「map 和 unordered_map 的底层实现与选型」「红黑树的五个性质，为什么 map 用红黑树不用 AVL」「哈希冲突怎么解决」「rehash 什么时候发生，迭代器失效吗」「自定义类型做 map key 和 unordered_map key 分别需要什么」 |
| **技术栈** | -O2 基准（无 ASan），跑 3 次取中位 |
| **前置** | 项目 9 |
| **⚠️ 风险** | 计时受机器负载波动影响：用相对结论（有序性/复杂度量级）而不是绝对毫秒数 |
| **验收标准** | ① 10 万随机数两容器插入/查找/有序遍历各计时（数据落盘记录，量级符合预期：O(log n) vs 均摊 O(1)）；② 自定义 struct 同时作 map key（operator<）与 unordered_map key（hash+equal）编译运行通过；③ 负载因子/bucket_count/rehash 前后变化实测打印，rehash 后旧迭代器失效现象记录 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「map 红黑树 vs unordered_map 哈希」（docs/cpp.md 项目 20）。约 130 行：① bench.cpp 10 万随机数两容器插入/查找/有序遍历计时（-O2、3 次取中位、结果打印）；② custom_key.cpp 自定义 struct 同时作两种容器的 key（operator< + 特化 hash + equal）；③ rehash.cpp 打印负载因子/桶数变化与迭代器失效现象。clang++ -std=c++20 -O2。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 21：string、SSO 与 string_view

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~90 行 |
| **核心知识点** | SSO 小字符串优化原理与阈值、string 内存布局（指针/大小/容量 或 union 内联）、c_str 悬空、string_view 悬挂风险、substr 代价对比 |
| **覆盖面试题** | 「什么是 SSO，解决什么问题」「返回函数局部 string 的 c_str 会发生什么」「string_view 的悬挂风险，什么时候该用/不该用」「string 一定在堆上分配吗」「std::string 线程安全吗」 |
| **技术栈** | ASan；地址打印判 SSO（栈 vs 堆区间） |
| **前置** | 项目 3、19 |
| **⚠️ 风险** | SSO 阈值是 libc++ 实现细节（约 22 字节），标准不保证——面试口径：讲原理 + 实测值，不说死标准 |
| **验收标准** | ① 二分/逐长度实测本机 SSO 阈值边界：短串 data() 落栈地址区间、长串落堆区间，边界值记录（libc++ 预期 22）；② 返回局部 string 的 c_str 悬空被 ASan 捕获（记录报告）；③ string_view 指向临时 string 的悬挂复现 + ASan 报告，再用「先拷贝再存 view」修复 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「string、SSO 与 string_view」（docs/cpp.md 项目 21）。约 90 行：① sso.cpp 从长度 1 起逐长度构造 string，打印 data() 地址区分栈/堆，实测 SSO 阈值边界；② c_str_dangling.cpp 返回局部 string 的 c_str 复现悬空；③ sv_dangling.cpp string_view 指向临时对象复现 + 修复版。clang++ -std=c++20 -fsanitize=address。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 22：C++17 实用特性包 —— 结构化绑定/optional/variant/any

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~120 行 |
| **核心知识点** | 结构化绑定（数组/结构体/pair）、optional 语义与 value_or/has_value、variant + std::visit（穷尽性）、any 类型擦除、try_emplace/insert_or_assign、if 初始化语句（C++17） |
| **覆盖面试题** | 「optional 相比返回指针或错误码的优势」「variant 和 union 的区别（安全性与当前索引）」「std::visit 的原理（按 index 分发）」「any 的类型擦除怎么实现的」「结构化绑定能绑定哪些东西」「C++17 列一张新特性清单」 |
| **技术栈** | clang++ 基线 |
| **前置** | 项目 14 |
| **验收标准** | ① 「配置查表 + 三态状态机」小程序：optional 表示查无此项、variant 三态 + std::visit 分发，全部路径断言通过；② 结构化绑定 map 遍历 + 结构体解包运行通过；③ visit 漏分支的编译错误记录（variant 穷尽性检查）+ try_emplace 不覆盖已有值的断言 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「C++17 实用特性包」（docs/cpp.md 项目 22）。约 120 行：① config.cpp optional 查表（value_or/has_value 断言）+ try_emplace 不覆盖已有项；② state_machine.cpp variant 三态（Idle/Running/Failed）+ std::visit 分发，全路径断言；③ bindings.cpp 结构化绑定 map/结构体/pair 三例 + if 初始化语句。clang++ -std=c++20。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 23：C++20 Ranges 与协程入门

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~130 行 |
| **核心知识点** | views 惰性求值与管道组合、常用视图（iota/filter/transform/take）、协程三关键字（co_await/co_yield/co_return）、promise_type 最小实现、手写 Generator&lt;T&gt;、惰性验证 |
| **覆盖面试题** | 「ranges 视图和传统算法的区别，惰性体现在哪」「协程的三个关键字分别什么用」「co_yield 的作用，协程和普通函数的差别（可挂起可恢复）」「写一个生成器」「C++20 四大特性是哪些」 |
| **技术栈** | ✅ 实测协程头文件本机可编译运行；⚠️ std::generator 属 C++23 不依赖——手写 Generator 恰是本项目学习内容 |
| **前置** | 项目 18 |
| **验收标准** | ① 同一数据管道传统循环版 vs ranges 版结果一致断言，且 ranges 版无中间容器（用计数分配器或地址打印证明惰性）；② 手写 Generator<T>（promise_type + co_yield）：斐波那契无限序列按需取前 10 项正确；③ 惰性证据：构造生成器时打印「未执行」，首次迭代才打印「开始执行」（输出顺序断言） |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「C++20 Ranges 与协程入门」（docs/cpp.md 项目 23）。约 130 行：① pipeline.cpp 传统循环 vs ranges 管道（iota/filter/transform/take）结果一致断言 + 惰性证明；② generator.h 手写 Generator<T>（promise_type、initial_suspend/final_suspend/yield_value 最小实现，注意 noexcept 与 awaiter 细节）；③ fib.cpp 用生成器产斐波那契取前 10 项 + 惰性打印断言。clang++ -std=c++20。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

## 🗂️ 第六阶段：并发编程与终极串联（项目 24-27）

> **目标**：C++ 后台面试必考区——线程、锁、内存序、异步；最后手写线程池把 27 个项目的知识点一次串完，形成可讲的完整作品

### [ ] 项目 24：线程与锁 —— 死锁复现与避免

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~110 行 |
| **核心知识点** | thread/join/detach、mutex/lock_guard/unique_lock/scoped_lock（C++17）、死锁四个必要条件与破坏策略、shared_mutex 读写锁、锁序规范 |
| **覆盖面试题** | 「死锁的四个必要条件与避免方法」「lock_guard 和 unique_lock 的区别（能否手动 lock/条件变量配套）」「C++17 scoped_lock 是什么」「同一个线程能两次 lock 同一个 mutex 吗（递归锁）」「detach 的风险」 |
| **技术栈** | `-pthread`；数据竞争检测用 `-fsanitize=thread`（⚠️ TSan 与 ASan 不能同开，分两次编译各跑一轮） |
| **前置** | 项目 13（std::function 传任务） |
| **⚠️ 风险** | 死锁版本会真 hang：跑之前想好 Ctrl-C；macOS 无默认 timeout 命令，不必为此装 coreutils |
| **验收标准** | ① 双锁交叉死锁版：多次运行必 hang（记录现象）→ scoped_lock 修复版连跑 100 次 0 hang（脚本计数）；② 未加锁共享计数版被 TSan 报告捕获（记录 race 报告），加 mutex 后 TSan 干净退出 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「线程与锁：死锁复现与避免」（docs/cpp.md 项目 24）。约 110 行：① deadlock.cpp 两线程按相反顺序锁两把 mutex 死锁 + scoped_lock 修复版；② race.cpp 未加锁多线程计数（供 TSan 捕获）+ mutex/lock_guard/unique_lock 三种保护版；③ loop100.sh 循环跑修复版 100 次计数。clang++ -std=c++20 -pthread，竞争检测轮 -fsanitize=thread。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 25：atomic 与内存序 —— 手写自旋锁

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~120 行 |
| **核心知识点** | atomic 基本 API（load/store/exchange/compare_exchange）、x++ 非原子（读改写三步）、六种 memory_order 与 acquire-release 配对、seq_cst 默认、volatile 不解决并发、自旋锁、ABA 概念 |
| **覆盖面试题** | 「atomic 是怎么实现的（硬件原子指令）」「memory_order 六种分别什么含义，哪些会配对」「acquire/release 的语义（建立同步关系）」「volatile 能解决线程安全问题吗（不能，只防编译器优化）」「CAS 是什么，ABA 问题是什么」 |
| **技术栈** | `-pthread` |
| **前置** | 项目 24 |
| **验收标准** | ① 8 线程 × 10 万次 ++：非原子版实测丢失更新（差值落盘记录）、atomic 版 0 丢失断言（连跑 5 次）；② 手写 SpinLock（exchange acquire / store release）保护临界区，并发计数与 atomic 版结果一致断言；③ relaxed vs acquire-release vs seq_cst 三档行为差异实验各一例（输出记录） |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「atomic 与内存序：手写自旋锁」（docs/cpp.md 项目 25）。约 120 行：① counter.cpp 8 线程 10 万次：裸 int vs atomic<int> 计数对比断言；② spinlock.h 手写 SpinLock（atomic_flag 或 exchange，acquire/release 配对，注释标明内存序理由）；③ memorder.cpp relaxed/acquire-release/seq_cst 三档演示。clang++ -std=c++20 -pthread。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 26：异步编程与线程安全单例

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~120 行 |
| **核心知识点** | promise/future/packaged_task 三者分工、std::async launch 策略与返回 future 析构阻塞的坑、shared_future、Meyers 单例（C++11 magic static 线程安全）、DCLP 为什么要 atomic、call_once |
| **覆盖面试题** | 「future/promise/packaged_task/async 四者的关系」「std::async 有什么坑（返回的 future 析构会阻塞等任务完成）」「C++11 起局部 static 单例初始化线程安全吗（magic static 保证）」「双重检查锁定为什么要用 atomic」「call_once 和 once_flag 的用法」 |
| **技术栈** | `-pthread` |
| **前置** | 项目 25 |
| **验收标准** | ① 三种单例（裸双检不加锁版 / Meyers 版 / call_once 版）：16 线程并发首次获取，裸版实测构造计数 >1（竞态记录）、两个安全版构造计数 ==1 断言连跑 10 次；② promise/future 跨线程传值 + packaged_task 投递任务取回结果，值断言正确；③ async 返回的 future 立即析构阻塞现象实验（时间戳打印记录） |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「异步编程与线程安全单例」（docs/cpp.md 项目 26）。约 120 行：① singleton.cpp 裸双检版（故意不加 atomic，供观察竞态）/ Meyers magic static 版 / call_once 版，16 线程并发获取统计构造次数；② async.cpp promise/future 跨线程传值 + packaged_task 投递求和任务 + async future 析构阻塞时间戳实验。clang++ -std=c++20 -pthread。附验收命令。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

### [ ] 项目 27：🏁 手写线程池（终极串联）

| 项目信息 | 详情 |
|:---|:---|
| **行数** | ~180 行 |
| **核心知识点** | 任务队列 + mutex + condition_variable（while 防虚假唤醒）、submit 完美转发 + packaged_task 返回 future、优雅退出（等队列清空再 join）、工作线程 RAII 管理、串联项目 11/12/13/24/25/26 全部要点 |
| **覆盖面试题** | 「手写一个线程池」（大厂手撕最高频题之一）「线程池怎么优雅退出（shutdown 两阶段）」「提交的任务怎么拿到返回值（packaged_task + future）」「工作线程为什么用 while 而不是 if 等条件变量」「线程数怎么定（CPU 密集 ≈ 核数、IO 密集可更多）」 |
| **技术栈** | `-pthread`；验证 ASan 一轮 + -O2 一轮 |
| **前置** | 项目 24、25、26（并强依赖 12 完美转发、13 std::function） |
| **验收标准** | ① 并发提交 1000 个计数任务全部完成且结果 == 1000，连跑 10 次全对（脚本计数）；② submit 返回 future 拿到带参计算结果正确（含引用传参转发场景）；③ 析构等全部任务完成后退出，ASan 零泄漏；④（选做）与逐任务 std::async 各跑 1 万小任务对比吞吐，数据落盘 |

**🤖 开始提示词**：
> `我要开始 C++ 清单项目「手写线程池」（docs/cpp.md 项目 27，终极串联）。约 180 行：① thread_pool.h：固定工作线程组、任务队列 std::function<void()>、submit 用完美转发 + packaged_task 返回 future、条件变量 while 等待、析构等队列清空再 join（注释逐条标明对应考点：完美转发/RAII/死锁避免/虚假唤醒）；② test_pool.cpp 1000 任务计数断言、带参任务 future 断言、shutdown 后提交行为；③ bench.cpp（选做）对比 std::async。clang++ -std=c++20 -pthread。附验收命令（ASan 与 -O2 两轮）。只输出代码。`

**完成日期**：________
**踩坑记录**：________

---

## 📅 周计划

| 周次 | 内容 | 项目数 |
|:---|:---|:---:|
| **第 1 周** | 项目 1-3（编译链接 / 指针 const / 内存分区）| 3 |
| **第 2 周** | 项目 4-6（MyString / SharedPtr / Rule of Five）| 3 |
| **第 3 周** | 项目 7-9（vtable / 菱形继承 / 运算符重载）| 3 |
| **第 4 周** | 项目 10-13（四种 cast / 值类别 / 完美转发 / lambda）| 4 |
| **第 5 周** | 项目 14-16（特性包 / Stack<T> / 可变参数模板）| 3 |
| **第 6 周** | 项目 17-19（SFINAE / Concepts / vector 深挖）| 3 |
| **第 7 周** | 项目 20-22（关联容器 / SSO / C++17 特性包）| 3 |
| **第 8 周** | 项目 23-25（Ranges 协程 / 死锁 / atomic）| 3 |
| **第 9 周** | 项目 26-27（异步单例 / 🏁 手写线程池）| 2 |

## 🏆 里程碑

- [ ] **完成项目 1-5** → 内存与值语义过关：new/malloc、深浅拷贝、智能指针原理能徒手讲清
- [ ] **完成项目 6-10** → 对象模型过关：vtable、菱形继承、四种 cast 的追问不再心虚
- [ ] **完成项目 11-14** → 现代 C++ 入门：移动语义 / 完美转发 / lambda 本质讲得明白
- [ ] **完成项目 15-18** → 泛型功夫：SFINAE → if constexpr → concepts 演进线能口述，模板源码能读
- [ ] **完成项目 19-23** → STL 深挖过关：容器底层、SSO、ranges/协程全在射程内
- [ ] **完成项目 24-27** → 并发过关 + 🏁 手写线程池脱稿完成，作品集 +1

## 📝 每日日志

| 日期 | 项目 | 耗时 | 收获 | 踩坑 |
|:---|:---|:---:|:---|:---|
| | | | | |

## 🔧 环境配置

```bash
# 0. 已就绪（2026-11-11 实测，无需安装）
#    clang++ 21.0.0 —— -std=c++20 全特性可用：concepts / ranges / 协程头文件已实测编译运行通过 ✅
#    cmake 4.4.4、make、brew、lldb ✅
#    ASan：clang++ 自带 -fsanitize=address ✅（泄漏检测统一走它）
#    TSan：clang++ 自带 -fsanitize=thread ✅（项目 24 用；⚠️ 与 ASan 不能同开）
# 1. 可选安装（不装不阻塞任何项目）
#    brew install ninja        # 想用 ninja 生成器时装；make 完全够用
#    brew install coreutils    # 想要 timeout/gtimeout 命令时装；死锁实验 Ctrl-C 也行
# 2. 本机不可用（不要踩坑）
#    valgrind ❌ macOS 新版不可用 → 内存泄漏一律用 ASan
#    gdb ❌ macOS 无 → 调试用 lldb
# 3. 每项目统一编译模板（core/NN_xxx/ 下独立编译）
#    clang++ -std=c++20 -Wall -Wextra -fsanitize=address -o out main.cpp   # 基线
#    并发项目（24-27）加 -pthread
#    基准/实测类（19/20）去 ASan 用 -O2，跑 3 次取中位
```

## ⚠️ 能力实测结论表

| 能力 | 用在哪 | 实测结论 |
|:---|:---|:---|
| clang++ `-std=c++20` 全特性（concepts/ranges/协程头） | 全清单基线、项目 18/23 | ✅ 2026-11-11 本机编译运行通过（探针程序 sum=60 val=3） |
| `-fsanitize=address` 抓越界/UAF/配对错误 | 项目 3/5/27 等 | ✅ 实测可用（heap-buffer-overflow、"attempting free not malloc()-ed" 均真实报出） |
| ASan LeakSanitizer 泄漏检测 | 曾计划项目 3 泄漏检测 | ❌ macOS 实测不支持（"detect_leaks is not supported"；显式开启会让 ASan 初始化失效）→ 泄漏用构造/析构计数断言替代（泄漏的定义本身），Linux 上同代码可走 LSan |
| `-fsanitize=thread` | 项目 24 数据竞争检测 | ⚠️ clang 自带，待开工实测（与 ASan 互斥，分两次编译） |
| valgrind | 曾计划的泄漏检测 | ❌ macOS 新版不可用，已用 ASan 替代 |
| gdb 调试 | 曾计划的调试器 | ❌ macOS 无，用 lldb 替代（实测随 Xcode CLT 提供） |
| std::generator（C++23） | 项目 23 生成器 | ⚠️ 不依赖——手写 Generator 恰是学习目标 |
| Apple clang 对 SSO 阈值/扩容倍数等实现细节 | 项目 19/21 | ⚠️ 属 libc++ 实现细节，开工实测后填进项目踩坑记录，面试按「实测值+标准不保证」口径 |
