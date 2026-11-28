# 案 10 · 精灵场景（sprite_scene）

**现象**：exit 139（SIGSEGV，取指故障）；stderr 无横幅，stdout 自述停在 `[scene] sprite 1 tick` 之后（boss 正常 tick、minion 未打印）。

**四要素**：
- 崩溃函数：`tick_scene`（虚调用经腐蚀的 vptr 跳进垃圾地址，bt #0 无名帧）
- 案发行号：`sprite_scene.cpp:41`（`actors[i]->tick();`）；真凶写点在 `sprite_scene.cpp:35`（emit 的 memcpy 越界）——两层结论
- 根因：`emit` 的 memcpy 按"本帧粒子数 + 1"拷贝，越界 8 字节正好写进相邻实体的 vptr：vptr 被改成粒子池内伪表地址（&slot[20]），slot[20] 里是 0xdeadbe00——虚调用加载它当函数入口，取指 SIGSEGV
- 修复建议：拷贝长度以池容量为界（校验 n ≤ kParticles）；粒子写入用带边界的容器/`std::span`，杜绝源长度由调用方随意传入

**证据链**（评分点）：
1. bt 全景：`gdb -q -batch -ex 'bt 8' sprite_scene core`——#0 无名帧 + #1 业务帧：

```text
#0  0x00000000deadbe00 in ?? ()
#1  (anonymous namespace)::tick_scene (actors=..., n=2) at sprite_scene.cpp:41
#2  main () at sprite_scene.cpp:67
```

2. 故障地址即跳转目标：`p $_siginfo._sifields._sigfault.si_addr` → `0xdeadbe00`，与 bt #0 的 PC 一致（执行而非读写的故障形态）。
3. vptr 对证：正常实体（boss，未打印需在 frame 1 中对照）vptr 指向 .rodata 的 vtable；被踩实体经 `frame 1; p/x *(unsigned long*)actors[1]`：

```text
$1 = 0xaaab02612360      ← 指向堆内粒子池（pool=0xaaab026122c0，&slot[20]=+0xa0），不是 vtable 段
```

`x/1gx` 该地址读出的"虚函数入口"= 0xdeadbe00（伪表内容来自粒子样本槽位）。
4. 布局对账：stdout 自述 `boss=…2b0 pool=…2c0 minion=…380`（pool 与 minion 相邻，slot[24] 即 minion 的 vptr 槽位）——越界写恰好落在对象头。
5. aarch64 细节：垃圾目标须 4 字节对齐（非对齐取指触发 SIGBUS/135 而非 SIGSEGV/139）——报告若提此点属加分项。

**评分**：崩溃函数 + 行号 4 分（两层结论：tick_scene:41 + memcpy 写点）；根因 3 分；修复 2 分；证据链 1 分
