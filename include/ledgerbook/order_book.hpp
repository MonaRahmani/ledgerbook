#pragma once

#include "ledgerbook/types.hpp"

#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

namespace ledgerbook {

class OrderBook {
public:
    std::vector<Trade> add_order(Order order);
    bool cancel_order(const std::string& order_id);
    OrderBookSnapshot snapshot() const { return {buys_, sells_}; }
    const std::vector<Order>& resting_buys() const { return buys_; }
    const std::vector<Order>& resting_sells() const { return sells_; }

private:
    std::vector<Order> buys_;
    std::vector<Order> sells_;
    std::unordered_set<std::string> active_order_ids_;
    std::uint64_t next_sequence_ = 0;
    std::uint64_t next_trade_id_ = 1;

    static bool higher_priority(const Order& a, const Order& b);
    static void sort_books(std::vector<Order>& orders, Side side);
};

} // namespace ledgerbook
