#include "ledgerbook/csv.hpp"
#include "ledgerbook/order_book.hpp"

#include <cassert>
#include <iostream>

using namespace ledgerbook;

Order order(const char* id, Side side, const char* price, std::int64_t quantity, const char* timestamp, std::uint64_t seq) {
    return {id, side, parse_price_ticks(price), quantity, timestamp, seq};
}

void matches_price_time_and_partial_fills() {
    OrderBook book;
    assert(book.add_order(order("b1", Side::Buy, "100", 10, "2024-01-01T00:00:01Z", 0)).empty());
    assert(book.add_order(order("b2", Side::Buy, "100", 5, "2024-01-01T00:00:02Z", 1)).empty());
    auto trades = book.add_order(order("s1", Side::Sell, "99", 12, "2024-01-01T00:00:03Z", 2));
    assert(trades.size() == 2);
    assert(trades[0].buy_order_id == "b1" && trades[0].quantity == 10 && trades[0].price_ticks == parse_price_ticks("100"));
    assert(trades[1].buy_order_id == "b2" && trades[1].quantity == 2);
    assert(book.resting_buys().size() == 1 && book.resting_buys()[0].quantity == 3);
}

void prefers_best_price_before_time() {
    OrderBook book;
    book.add_order(order("b1", Side::Buy, "100", 1, "2024-01-01T00:00:02Z", 1));
    book.add_order(order("b2", Side::Buy, "101", 1, "2024-01-01T00:00:03Z", 2));
    auto trades = book.add_order(order("s1", Side::Sell, "99", 2, "2024-01-01T00:00:04Z", 3));
    assert(trades.size() == 2 && trades[0].buy_order_id == "b2" && trades[1].buy_order_id == "b1");
}

void does_not_cross_and_formats_prices() {
    OrderBook book;
    book.add_order(order("s1", Side::Sell, "101.25", 2, "1", 0));
    assert(book.add_order(order("b1", Side::Buy, "101.24", 2, "2", 1)).empty());
    assert(format_price_ticks(parse_price_ticks("101.25000000")) == "101.25");
}

void cancels_active_orders_only() {
    OrderBook book;
    book.add_order(order("b1", Side::Buy, "100", 5, "1", 0));
    assert(book.cancel_order("b1"));
    assert(book.resting_buys().empty());
    assert(!book.cancel_order("b1"));
    book.add_order(order("b1", Side::Buy, "100", 2, "2", 1));
    const auto trades = book.add_order(order("s1", Side::Sell, "99", 2, "3", 2));
    assert(trades.size() == 1 && !book.cancel_order("b1"));
}

void market_orders_take_best_prices_without_resting() {
    OrderBook book;
    book.add_order(order("s1", Side::Sell, "101", 2, "1", 0));
    book.add_order(order("s2", Side::Sell, "102", 3, "2", 1));
    auto market = order("m1", Side::Buy, "0", 4, "3", 2);
    market.type = OrderType::Market;
    market.time_in_force = TimeInForce::ImmediateOrCancel;
    const auto trades = book.add_order(market);
    assert(trades.size() == 2);
    assert(trades[0].sell_order_id == "s1" && trades[0].price_ticks == parse_price_ticks("101") && trades[0].quantity == 2);
    assert(trades[1].sell_order_id == "s2" && trades[1].price_ticks == parse_price_ticks("102") && trades[1].quantity == 2);
    assert(book.resting_sells().size() == 1 && book.resting_sells()[0].order_id == "s2" && book.resting_sells()[0].quantity == 1);
    assert(book.resting_buys().empty());
}

void immediate_or_cancel_drops_unfilled_quantity() {
    OrderBook book;
    book.add_order(order("s1", Side::Sell, "100", 2, "1", 0));
    auto ioc = order("b1", Side::Buy, "101", 5, "2", 1);
    ioc.time_in_force = TimeInForce::ImmediateOrCancel;
    const auto trades = book.add_order(ioc);
    assert(trades.size() == 1 && trades[0].quantity == 2);
    assert(book.resting_buys().empty());
}

int main() {
    matches_price_time_and_partial_fills();
    prefers_best_price_before_time();
    does_not_cross_and_formats_prices();
    cancels_active_orders_only();
    market_orders_take_best_prices_without_resting();
    immediate_or_cancel_drops_unfilled_quantity();
    std::cout << "All ledgerbook tests passed\n";
}
