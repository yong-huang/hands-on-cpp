/* =============================================================================
 * order_book.cpp —— 限价挂单簿与收盘集合竞价
 *
 * 业务行为：
 *   1. 开盘：限价挂单逐笔入簿。整簿 3000 档、每档 64 字节，簿缓冲
 *      整块向系统映射；基址随开盘自述落盘，供盘后对账；
 *   2. 收盘集合竞价：撮合前把游标停在约定档位，本轮市价档全部成交、
 *      成交单移出簿，限价单继续挂簿，游标按约定交盘后结算续跑；
 *   3. 清仓收缩：竞价结束后把闲置容量归还系统，簿缓冲按存活挂单数
 *      重新落位；
 *   4. 盘后结算：从撮合游标档位读出首笔挂单，产出结算行。
 * ============================================================================= */
#include <cstdio>       /* printf/snprintf/setvbuf */
#include <cstdint>      /* uint64_t */
#include <vector>       /* vector */

/* 单笔限价挂单：64 字节整档 */
struct Order {
    uint64_t id;         /* 挂单号 */
    char     side;       /* B=买 S=卖 */
    double   price;      /* 委托价 */
    uint32_t qty;        /* 委托量 */
    char     batch[36];  /* 撮合批次标记 */
};
static_assert(sizeof(Order) == 64, "order slot must be 64 bytes");

static constexpr size_t kBookSlots  = 3000;   /* 整簿档位数（192KB 缓冲） */
static constexpr size_t kMarketable = 1200;   /* 竞价市价档：全部成交出簿 */
static constexpr size_t kCursorSlot = 2000;   /* 撮合游标约定档位 */

/* 开盘：限价挂单逐笔入簿 */
static void seed_book(std::vector<Order> &book) {
    book.reserve(kBookSlots);
    for (size_t i = 0; i < kBookSlots; ++i) {
        Order o{};
        o.id = 900000 + i;
        o.side = (i % 2 == 0) ? 'B' : 'S';
        o.price = 100.0 + (double)(i % 64) * 0.25;
        o.qty = 10 + (uint32_t)(i % 7);
        std::snprintf(o.batch, sizeof o.batch, "open-%04zu", i);
        book.push_back(o);
    }
    std::printf("book: %zu resting orders, buffer %zu bytes @%p\n",
                book.size(), book.capacity() * sizeof(Order),
                (void *)book.data());
}

/* 收盘集合竞价：游标停约定档位，市价档成交出簿，游标交结算续跑 */
static std::vector<Order>::const_iterator close_auction(std::vector<Order> &book) {
    auto cursor = book.cbegin() + kCursorSlot;
    std::printf("auction: cursor parked at slot %zu (order #%llu %c %.2f x%u)\n",
                kCursorSlot, (unsigned long long)cursor->id, cursor->side,
                cursor->price, cursor->qty);
    book.erase(book.begin(), book.begin() + kMarketable);   /* 成交单移出簿 */
    std::printf("auction: %zu fills swept out, %zu resting\n",
                kMarketable, book.size());
    return cursor;
}

/* 清仓收缩：闲置容量归还系统 */
static void release_idle_capacity(std::vector<Order> &book) {
    book.shrink_to_fit();
    std::printf("close: idle capacity returned, buffer at %zu slots\n",
                book.capacity());
}

/* 盘后结算：从撮合游标档位出首笔结算行 */
static void settle_from(const std::vector<Order>::const_iterator &cursor) {
    std::printf("settle: resuming at parked cursor\n");
    std::printf("settle: order #%llu %c %.2f x%u -> settlement line\n",
                (unsigned long long)cursor->id, cursor->side,
                cursor->price, cursor->qty);
}

int main() {
    setvbuf(stdout, NULL, _IONBF, 0);   /* 无缓冲：自述逐行落袋 */

    std::vector<Order> book;
    seed_book(book);
    auto cursor = close_auction(book);
    release_idle_capacity(book);

    std::printf("settle: after-hours settlement pass starts\n");
    settle_from(cursor);
    std::printf("settle: done\n");
    return 0;
}
