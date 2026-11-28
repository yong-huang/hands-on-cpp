/* =============================================================================
 * conn_pool.cpp —— 数据库连接池服务
 *
 * 业务行为：
 *   1. 池负责连接生命周期：建立连接（dial）后登记进池内登记簿，
 *      登记簿由池统一保管、统一回收；
 *   2. 借出合同：请求线程通过 checkout 拿到连接指针，用 RAII 守卫
 *      持有——守卫析构即归还连接，释放归守卫管；
 *   3. 请求处理：在连接上执行一次查询往返（发查询、收应答）；
 *   4. 停机：close_all 清空登记簿，把登记在册的连接逐条回收。
 * ============================================================================= */
#include <cstdio>       /* printf/snprintf/setvbuf */
#include <cstring>      /* memset */
#include <memory>       /* unique_ptr */
#include <vector>       /* vector */

/* 连接对象：对端标识 + 握手令牌 + 收发缓冲，小体积常规块 */
struct Connection {
    int  fd;
    char peer[32];
    char token[16];
    char buf[8];

    explicit Connection(const char *endpoint) : fd(7) {
        std::snprintf(peer, sizeof peer, "%s", endpoint);
        std::snprintf(token, sizeof token, "tok-%d", fd);
        std::memset(buf, 0, sizeof buf);
        std::printf("  dial: connection to %s established (fd=%d, obj @%p)\n",
                    peer, fd, (void *)this);
    }
    ~Connection() {
        std::printf("  recycle: connection to %s closed (fd=%d)\n", peer, fd);
    }

    /* 查询往返：发查询、收应答 */
    size_t execute(const char *sql) {
        std::snprintf(buf, sizeof buf, "q");
        std::printf("query: '%s' sent over %s (token %s)\n", sql, peer, token);
        std::printf("query: %zu rows returned\n", (size_t)3);
        return 3;
    }
};

/* 连接池：登记簿统一保管在册连接 */
class ConnectionPool {
public:
    /* 建立连接并登记，随后按借出合同把指针交给请求线程 */
    Connection *checkout(const char *endpoint) {
        Connection *conn = new Connection(endpoint);
        roster_.emplace_back(conn);          /* 登记在册：池保管一份 */
        std::printf("pool: %s checked out (roster %zu)\n",
                    endpoint, roster_.size());
        return conn;
    }

    /* 停机：清空登记簿，逐条回收 */
    void close_all() {
        std::printf("pool: shutting down, recycling %zu connections\n",
                    roster_.size());
        roster_.clear();
    }

private:
    std::vector<std::unique_ptr<Connection>> roster_;
};

/* 请求线程：按借出合同用 RAII 守卫持有连接，作用域收尾自动归还 */
static void serve_query(Connection *lease, const char *sql) {
    std::unique_ptr<Connection> guard(lease);   /* 归还责任在守卫 */
    guard->execute(sql);
}   /* 守卫析构：连接归还 */

int main() {
    setvbuf(stdout, NULL, _IONBF, 0);   /* 无缓冲：自述逐行落袋 */

    ConnectionPool pool;
    std::printf("pool: checkout window open for db-primary:5432\n");
    Connection *lease = pool.checkout("db-primary:5432");

    serve_query(lease, "select balance from accounts where id=7719");
    std::printf("pool: request drained, lease back in flight\n");

    std::printf("main: shutting pool down\n");
    pool.close_all();
    std::printf("main: pool stopped\n");
    return 0;
}
