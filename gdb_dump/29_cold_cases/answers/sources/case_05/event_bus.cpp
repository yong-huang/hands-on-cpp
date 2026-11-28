/* =============================================================================
 * event_bus.cpp —— 行情事件总线服务
 *
 * 业务行为：
 *   1. 总线按通道挂载订阅：订阅方把 std::function 注册进总线，
 *      同一通道的事件到达时，总线逐个回调该通道在册的订阅者；
 *   2. 行情会话为订阅分配一块盘后快照缓冲（256KB，整块向系统映射），
 *      事件到达时回调把事件序号盖到快照头部的序号字段上；
 *   3. 会话收盘：会话对象析构，释放名下的快照缓冲；
 *   4. 盘后补偿窗口：收盘后晚到的行情事件仍按通道照常派发。
 * ============================================================================= */
#include <cstdint>      /* uint64_t */
#include <cstdio>       /* printf/setvbuf */
#include <cstring>      /* memset */
#include <functional>   /* std::function */
#include <map>          /* std::map */
#include <string>       /* std::string */

/* 快照缓冲：头部是会话序号，其余是逐笔行情区。整块越过系统大块映射
 * 阈值——分配时整段映射，释放时整段归还 */
struct SnapshotArena {
    uint64_t session_seq = 0;           /* 快照头：最近一次盖章的事件序号 */
    char     ticks[256 * 1024];         /* 逐笔行情区 */
};

/* 行情事件总线：通道 -> 订阅回调 */
class EventBus {
public:
    using QuoteHandler = std::function<void(uint64_t)>;

    void subscribe(const char *channel, QuoteHandler handler) {
        channels_[channel] = std::move(handler);
        std::printf("bus: subscriber attached on '%s' (roster %zu)\n",
                    channel, channels_.size());
    }

    /* 派发：事件到达，逐个回调该通道在册的订阅者 */
    void dispatch(const char *channel, uint64_t seq) {
        std::printf("bus: dispatch '%s' seq=%llu\n",
                    channel, (unsigned long long)seq);
        auto it = channels_.find(channel);
        if (it != channels_.end())
            it->second(seq);
    }

private:
    std::map<std::string, QuoteHandler> channels_;
};

/* 深度通道订阅：盘口快照序号回执（无状态回调） */
static void on_depth_receipt(uint64_t seq) {
    std::printf("depth: receipt sent for seq %llu\n", (unsigned long long)seq);
}

/* 行情会话：分配快照缓冲，并把逐笔通道的订阅挂进总线 */
class QuoteSession {
public:
    QuoteSession(EventBus &bus, const char *channel)
        : bus_(bus), channel_(channel) {
        arena_ = new SnapshotArena;
        std::memset(arena_->ticks, 0, sizeof arena_->ticks);
        /* 订阅回调：事件序号盖到快照头部。快照以引用方式进入回调，
         * 回调里记的是缓冲地址，缓冲的生死归会话管 */
        bus_.subscribe(channel_, [&snap = *arena_](uint64_t seq) {
            snap.session_seq = seq;
        });
        std::printf("session: arena %zu bytes mapped @%p on channel '%s'\n",
                    sizeof(SnapshotArena), (void *)arena_, channel_);
    }

    /* 收盘：会话注销，名下快照缓冲释放 */
    ~QuoteSession() {
        delete arena_;
        std::printf("session: closed, arena released\n");
    }

    QuoteSession(const QuoteSession &) = delete;
    QuoteSession &operator=(const QuoteSession &) = delete;

private:
    EventBus      &bus_;
    const char    *channel_;
    SnapshotArena *arena_;
};

int main() {
    setvbuf(stdout, NULL, _IONBF, 0);   /* 无缓冲：自述逐行落袋 */

    EventBus bus;
    bus.subscribe("depth", on_depth_receipt);   /* 深度通道：常驻订阅 */
    {
        QuoteSession session(bus, "ticks");     /* 盘中：行情会话上线 */
        bus.dispatch("ticks", 4113300);         /* 盘中行情：正常盖章 */
        bus.dispatch("depth", 4113300);         /* 盘中深度：正常回执 */
    }   /* 收盘：会话注销，快照缓冲释放 */

    std::printf("bus: after-hours compensation window opens\n");
    bus.dispatch("depth", 4113306);             /* 盘后深度：常驻订阅照常 */
    bus.dispatch("ticks", 4113306);             /* 盘后晚到行情：照常派发 */
    std::printf("bus: dispatch round done\n");
    return 0;
}
