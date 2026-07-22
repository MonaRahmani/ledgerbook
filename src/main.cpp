#include "ledgerbook/csv.hpp"
#include "ledgerbook/order_book.hpp"

#include <iostream>

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: ledgerbook <orders.csv> <trades.csv>\n";
        return 2;
    }
    try {
        ledgerbook::OrderBook book;
        std::vector<ledgerbook::Trade> trades;
        for (auto order : ledgerbook::read_orders_csv(argv[1])) {
            auto new_trades = book.add_order(std::move(order));
            trades.insert(trades.end(), new_trades.begin(), new_trades.end());
        }
        ledgerbook::write_trades_csv(argv[2], trades);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
