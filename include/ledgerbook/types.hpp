#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ledgerbook {

enum class Side { Buy, Sell };
enum class OrderType { Limit, Market };
enum class TimeInForce { GoodTilCancelled, ImmediateOrCancel };

struct Order {
    std::string order_id;
    Side side;
    std::int64_t price_ticks = 0;
    std::int64_t quantity;
    std::string timestamp;
    std::uint64_t sequence = 0;
    OrderType type = OrderType::Limit;
    TimeInForce time_in_force = TimeInForce::GoodTilCancelled;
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
