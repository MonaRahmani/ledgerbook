#include "ledgerbook/order_book.hpp"

#include <algorithm>
#include <stdexcept>

namespace ledgerbook {

bool OrderBook::higher_priority(const Order& a, const Order& b) {
    if (a.timestamp != b.timestamp) return a.timestamp < b.timestamp;
    return a.sequence < b.sequence;
}

void OrderBook::sort_books(std::vector<Order>& orders, Side side) {
    std::sort(orders.begin(), orders.end(), [side](const Order& a, const Order& b) {
        if (a.price_ticks != b.price_ticks) {
            return side == Side::Buy ? a.price_ticks > b.price_ticks
                                     : a.price_ticks < b.price_ticks;
        }
        return higher_priority(a, b);
    });
}

std::vector<Trade> OrderBook::add_order(Order order) {
    if (order.quantity <= 0 || order.order_id.empty() ||
        (order.type == OrderType::Limit && order.price_ticks < 0)) {
        throw std::invalid_argument("order must have an id, positive quantity, and a valid price");
    }
    if (active_order_ids_.count(order.order_id) != 0) {
        throw std::invalid_argument("order id is already active: " + order.order_id);
    }
    order.sequence = next_sequence_++;

    std::vector<Trade> trades;
    auto& opposite = order.side == Side::Buy ? sells_ : buys_;
    const auto crosses = [&]() {
        if (opposite.empty()) return false;
        if (order.type == OrderType::Market) return true;
        return order.side == Side::Buy ? order.price_ticks >= opposite.front().price_ticks
                                       : order.price_ticks <= opposite.front().price_ticks;
    };

    while (order.quantity > 0 && crosses()) {
        Order& resting = opposite.front();
        const auto fill = std::min(order.quantity, resting.quantity);
        const auto& buy = order.side == Side::Buy ? order : resting;
        const auto& sell = order.side == Side::Sell ? order : resting;
        trades.push_back({next_trade_id_++, buy.order_id, sell.order_id,
                          resting.price_ticks, fill, order.timestamp});
        order.quantity -= fill;
        resting.quantity -= fill;
        if (resting.quantity == 0) {
            active_order_ids_.erase(resting.order_id);
            opposite.erase(opposite.begin());
        }
    }

    if (order.quantity > 0 && order.type == OrderType::Limit &&
        order.time_in_force == TimeInForce::GoodTilCancelled) {
        active_order_ids_.insert(order.order_id);
        (order.side == Side::Buy ? buys_ : sells_).push_back(std::move(order));
        sort_books(order.side == Side::Buy ? buys_ : sells_, order.side);
    }
    return trades;
}

bool OrderBook::cancel_order(const std::string& order_id) {
    if (active_order_ids_.count(order_id) == 0) return false;
    auto remove = [&order_id](std::vector<Order>& orders) {
        const auto it = std::find_if(orders.begin(), orders.end(), [&order_id](const Order& order) {
            return order.order_id == order_id;
        });
        if (it == orders.end()) return false;
        orders.erase(it);
        return true;
    };
    const bool removed = remove(buys_) || remove(sells_);
    if (removed) active_order_ids_.erase(order_id);
    return removed;
}

} // namespace ledgerbook
