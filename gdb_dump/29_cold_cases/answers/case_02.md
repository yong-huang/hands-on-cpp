# 案 02 · INI 解析器：嵌套节头触发的递归坟场

> 源码 `ini_parser.c`（配置中心下发 INI：`[name]` 普通节 / `[[name]]` 嵌套节，递归下降解析）

**现象**：exit 139（SIGSEGV）；stderr：无（SIGSEGV 无 glibc 横幅；崩溃前自述已打印到 stdout）

**四要素**：
- 崩溃函数：`parse_section`（最深一层；#0 帧停在函数入口行 29——新帧已无法建立）
- 案发行号：`ini_parser.c:40`（嵌套分支的递归下降行——bt 千帧全部停在该行）
- 根因：解析嵌套节 `[[rack7]]` 时，`[[` 分支在向内层下降前未消费外层 `[`，同一游标原位反复下降 → 无限递归 → 8MB 栈耗尽
- 修复建议：嵌套分支先推进游标越过外层 `[` 再递归，并给 `depth` 加硬上限（超过即按畸形配置报错返回）

**证据链**（评分点）：

1. `bt 30` 截断 —— 千层同名帧的标准像（真实输出；`#1` 起每帧的 `depth` 逐帧递减，帧间以此相辨）：

```text
#0  parse_section (cur=0x0, depth=0) at answers/sources/case_02/ini_parser.c:29
29	static int parse_section(const char **cur, int depth) {
#1  0x0000aaaac99909d4 in parse_section (cur=0xfffff95163a0, depth=104816) at answers/sources/case_02/ini_parser.c:40
#2  0x0000aaaac99909d4 in parse_section (cur=0xfffff95163a0, depth=104815) at answers/sources/case_02/ini_parser.c:40
...
#28 0x0000aaaac99909d4 in parse_section (cur=0xfffff95163a0, depth=104789) at answers/sources/case_02/ini_parser.c:40
```

   `#0` 连参数都读不出实值（栈已尽，帧未建完）——崩溃点在最深帧。

2. `bt -5` 看最外层 —— 完整下降链：`main → ini_load(depth 0 入口) → 千层 parse_section`（真实输出）：

```text
#104817 0x0000aaaac9990d28 in parse_section (cur=0xfffff95163a0, depth=0) at answers/sources/case_02/ini_parser.c:79
#104818 0x0000aaaac9990d7c in ini_load (text=0xaaaac9990e60 "[meta]\nregion=cn-north-7\n[[rack7]]\nshelf=A3\nunits=42\n") at answers/sources/case_02/ini_parser.c:86
#104819 0x0000aaaac9990e04 in main () at answers/sources/case_02/ini_parser.c:94
```

3. 全量帧数（`gdb -batch -ex 'bt' <bin> core | grep -c '^#'`）→ `104821` 帧，全部同名 —— "千层坟场"实锤。

4. si_addr 对 sp 测距 —— 栈前沿就是崩溃点（真实输出）：

```text
$1 = (void *) 0xfffff8d16ff0      # si_addr（si_code=1，SEGV_MAPERR）
sp             0xfffff8d17040
```

   `sp − si_addr = 0x50`（80 字节）——正好一帧的距离：`#1` 帧里递归调用发出、新帧的槽位落在未映射的栈底守护页上。

5. 程序自述佐证（崩溃前 stdout 落袋）：解析正常走到 `section depth=0 name=meta`、`key depth=0 region=cn-north-7`，之后卡在 `[[rack7]]` 再无输出 —— 递归在嵌套节头处原地打转。

6. 确定性：容器内连续 3 次均 exit 139、core 落盘（8531968 字节），bt 断言逐条命中（递归深度 10.4 万帧上下，随栈随机化有 ±小抖动，不影响定性）。

**评分**：崩溃函数+行号 4 分；根因 3 分；修复 2 分；证据链 1 分
