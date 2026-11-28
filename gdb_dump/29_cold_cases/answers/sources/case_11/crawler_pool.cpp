// 分布式爬虫 · 抓取工作池（悬案 11）
// 业务：主线程派 3 个 worker 并发抓取站点；robots 校验失败按策略跳过重试。
// 程序无参数，直接运行。
#include <cstdio>
#include <pthread.h>
#include <unistd.h>
#include <stdexcept>
#include <string>

namespace {

// 待抓站点：depth>1 的站点需走 robots 深度校验
struct Site {
    std::string host;
    int depth;
};

void fetch_page(const std::string& host, int page) {
    std::printf("[worker %s] page %d fetched\n", host.c_str(), page);
}

// 工作体：抓满 4 页后按深度做 robots 深度校验
void* crawl_worker(void* arg) {
    Site* site = static_cast<Site*>(arg);
    std::printf("[worker %s] start (depth=%d)\n", site->host.c_str(), site->depth);
    for (int page = 0; page < 4; ++page) {
        fetch_page(site->host, page);
        usleep(80 * 1000);
    }
    if (site->depth > 1) {
        // 深度站点校验不通过：上报策略层（异常沿 worker 栈向上找策略处理块）
        throw std::runtime_error(
            "CRAWL-9017 robots refuse site=" + site->host +
            " depth=" + std::to_string(site->depth));
    }
    std::printf("[worker %s] done\n", site->host.c_str());
    return nullptr;
}

}  // namespace

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    Site sites[] = {
        {"index-cache-01", 1},
        {"media-archive-07", 1},
        {"research-walls-19", 2},
    };
    std::printf("[pool] 派 3 个 worker 并发抓取\n");
    pthread_t tids[3];
    for (int i = 0; i < 3; ++i) {
        pthread_create(&tids[i], nullptr, crawl_worker, &sites[i]);
    }
    for (int i = 0; i < 3; ++i) {
        pthread_join(tids[i], nullptr);
    }
    std::printf("[pool] 全部站点抓取完成\n");
    return 0;
}
