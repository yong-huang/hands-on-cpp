/* =============================================================================
 * cache_evict.cpp —— 指标快照缓存服务
 *
 * 业务行为：
 *   1. 服务把热点指标块加载进缓存：每个条目 = key + 大体积载荷 + 过期
 *      时间戳。标准载荷体积 256KB，内容按固定单元重复填充；
 *   2. 查询按 key 命中条目：先取载荷的零拷贝视图（string_view，只记
 *      指针与长度，不拷贝内容），随后做一轮过期驱逐；
 *   3. 驱逐把超过保留窗口的条目逐出缓存、腾出配额，然后视图交付上层，
 *      按载荷首字节做完整性校验。
 * ============================================================================= */
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

static constexpr size_t kPayloadBytes = 256 * 1024;  /* 快照块标准体积 */
static constexpr long   kKeepWindow   = 30;          /* 保留窗口（秒） */
static constexpr long   kNow          = 1800000000;  /* 本轮服务时钟 */

/* 缓存条目：key 是查询主键，payload 是整块快照 */
struct Snapshot {
    std::string key;
    std::string payload;
    long        expire_at;
};

static std::vector<Snapshot> g_cache;

/* 造一块标准体积的载荷：标签行重复填充，标签含运行期序号 */
static std::string build_payload(const char *prefix, int serial) {
    char tag[32];
    std::snprintf(tag, sizeof tag, "%s-%04d", prefix, serial);
    char unit[96];
    std::snprintf(unit, sizeof unit, "%s | sample 0123456789 abcdefghij padding\n",
                  tag);
    std::string s;
    while (s.size() < kPayloadBytes)
        s += unit;
    return s;
}

/* 过期驱逐：把超过保留窗口的条目逐出缓存 */
static void evict_expired(long now) {
    for (auto it = g_cache.begin(); it != g_cache.end(); ) {
        if (it->expire_at <= now) {
            std::printf("evict: %s (payload %zu bytes, expired %ld ago)\n",
                        it->key.c_str(), it->payload.size(),
                        now - it->expire_at);
            it = g_cache.erase(it);
        } else {
            ++it;
        }
    }
}

/* 查询：命中即取载荷视图，驱逐后交付首字节校验 */
static std::string_view serve_hot(const char *key, long now) {
    for (Snapshot &e : g_cache) {
        if (e.key != key)
            continue;
        std::string_view view = e.payload;    /* 零拷贝视图：只记 (指针,长度) */
        std::printf("hot: %s -> view (ptr=%p, len=%zu)\n",
                    key, (const void *)view.data(), view.size());
        evict_expired(now);                   /* 驱逐在交付前完成 */
        char head = view[0];                  /* 载荷首字节校验 */
        std::printf("hot: first byte '%c' handed over\n", head);
        return view;
    }
    return std::string_view{};
}

int main() {
    setvbuf(stdout, NULL, _IONBF, 0);         /* 无缓冲：自述在崩溃前全部落袋 */

    g_cache.push_back({"tsdb:block-7719", build_payload("CACHESNAP", 7719),
                       kNow + kKeepWindow});
    g_cache.push_back({"tsdb:block-3306", build_payload("CACHESNAP", 3306),
                       kNow - 1});
    std::printf("cache warm: %zu blocks, serving tsdb:block-3306\n",
                g_cache.size());

    std::string_view v = serve_hot("tsdb:block-3306", kNow);
    std::printf("serve done len=%zu\n", v.size());
    return 0;
}
