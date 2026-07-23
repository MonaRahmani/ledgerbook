#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ledgerbook {

enum class Side { Buy, Sell };

struct Order {
    std::string order_id;
    Side side;
    std::int64_t price_ticks;
    std::int64_t quantity;
    std::string timestamp;
    std::uint64_t sequence = 0;
};

struct Trade {
    std::uint64_t trade_id;
    std::string buy_order_id;
    std::string sell_order_id;
    std::int64_t price_ticks;
    std::int64_t quantity;
    std::string timestamp;
};

struct OrderBookSnapshot {
    std::vector<Order> buys;
    std::vector<Order> sells;
};

} // namespace ledgerbook
