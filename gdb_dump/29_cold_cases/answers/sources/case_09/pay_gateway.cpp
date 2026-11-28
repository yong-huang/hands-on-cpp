// 支付网关 · 订单校验流水线（悬案 09）
// 业务：网关按批次拉取待审订单，逐单做额度校验；校验通过即入账。
// 程序无参数，直接运行。
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr long kDailyLimitCents = 500000;  // 单日单户限额（分）

struct Order {
    std::string po;        // 采购单号
    std::string account;   // 收款账户
    long cents;            // 金额（分）
};

std::vector<Order> load_batch() {
    std::printf("[gateway] 拉取待审批次：3 单\n");
    std::vector<Order> batch;
    batch.push_back({"PAYGATE-3312-PO1001", "acct-supermarket-88", 128500});
    batch.push_back({"PAYGATE-3312-PO1002", "acct-warehouse-19", 456000});
    batch.push_back({"PAYGATE-3312-PO1003", "acct-lab-supply-04", 673000});
    return batch;
}

// 单笔额度校验：超限必须拒绝——异常携带完整业务上下文（单号/金额/限额）
void validate_order(const Order& order, long daily_limit) {
    std::printf("[gateway] 校验 %s：amount=%ld limit=%ld\n",
                order.po.c_str(), order.cents, daily_limit);
    if (order.cents > daily_limit) {
        throw std::runtime_error(
            "PAYGATE-3312 order=" + order.po +
            " amount=" + std::to_string(order.cents) +
            " exceeds daily_limit=" + std::to_string(daily_limit));
    }
}

// 审批流水线：逐单校验，通过则入账
void review_and_settle(const std::vector<Order>& batch, long daily_limit) {
    for (const Order& order : batch) {
        validate_order(order, daily_limit);
        std::printf("[gateway] 入账 %s → %s：%ld 分\n",
                    order.po.c_str(), order.account.c_str(), order.cents);
    }
}

}  // namespace

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::printf("[gateway] 结算窗口开启，daily_limit=%ld\n", kDailyLimitCents);
    std::vector<Order> batch = load_batch();
    review_and_settle(batch, kDailyLimitCents);
    std::printf("[gateway] 批次全部结算完成\n");
    return 0;
}
