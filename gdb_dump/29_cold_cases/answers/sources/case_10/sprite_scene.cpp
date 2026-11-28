// 精灵场景渲染器（悬案 10）
// 业务：场景里的实体每帧 tick 推进动画；粒子发射器负责把爆发粒子写入槽位。
// 程序无参数，直接运行。
#include <cstdio>
#include <cstdint>
#include <cstring>

namespace {

constexpr int kParticles = 24;   // 粒子槽位数
constexpr int kBurstLen = 24;    // 本帧爆发粒子数

// 场景实体：多态基类，vptr 在对象头
struct Sprite {
    long id;
    Sprite() : id(0) {}
    virtual void tick() { std::printf("[scene] sprite %ld tick\n", id); }
    virtual ~Sprite() = default;
};

// 粒子槽位池
struct ParticlePool {
    long slot[kParticles];
};

// 一块场景竞技场：头部实体 → 粒子池 → 相邻实体，堆上连续布局
struct Arena {
    Sprite boss;
    ParticlePool pool;
    Sprite minion;
};

// 把爆发粒子批量写入槽位（业务注释：一次拷完本帧粒子）
void emit(ParticlePool& pool, const long* burst, int n) {
    std::memcpy(pool.slot, burst, (n + 1) * sizeof(long));  // 按本帧粒子数拷贝
}

// 逐帧推进：实体经指针表调用（渲染器对外的统一实体接口）
void tick_scene(Sprite** actors, int n) {
    for (int i = 0; i < n; ++i) {
        actors[i]->tick();
    }
}

}  // namespace

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    Arena* arena = new Arena();
    arena->boss.id = 1;
    arena->minion.id = 2;

    // 粒子速度样本：0..23 号槽位；20 号样本是本帧的"超频粒子"
    long burst[kBurstLen + 1];
    for (int i = 0; i < kBurstLen; ++i) {
        burst[i] = 0x30 + i;
    }
    burst[20] = 0xdeadbe00UL;   // 4 对齐（否则 aarch64 报 SIGBUS）且未映射 → 取指 SIGSEGV
    burst[kBurstLen] = reinterpret_cast<long>(&arena->pool.slot[20]);

    std::printf("[scene] frame start: boss=%p minion=%p pool=%p\n",
                static_cast<void*>(&arena->boss),
                static_cast<void*>(&arena->minion),
                static_cast<void*>(&arena->pool));
    emit(arena->pool, burst, kBurstLen);
    Sprite* actors[] = { &arena->boss, &arena->minion };
    tick_scene(actors, 2);
    std::printf("[scene] frame end\n");
    delete arena;
    return 0;
}
