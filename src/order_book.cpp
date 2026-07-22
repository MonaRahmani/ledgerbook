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
    if (order.quantity <= 0 || order.price_ticks < 0 || order.order_id.empty()) {
        throw std::invalid_argument("order must have an id, positive quantity, and non-negative price");
    }

    std::vector<Trade> trades;
    auto& opposite = order.side == Side::Buy ? sells_ : buys_;
    const auto crosses = [&]() {
        if (opposite.empty()) return false;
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
        if (resting.quantity == 0) opposite.erase(opposite.begin());
    }

    if (order.quantity > 0) {
        (order.side == Side::Buy ? buys_ : sells_).push_back(std::move(order));
        sort_books(order.side == Side::Buy ? buys_ : sells_, order.side);
    }
    return trades;
}

} // namespace ledgerbook
