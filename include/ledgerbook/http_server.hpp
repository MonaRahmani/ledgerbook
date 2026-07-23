#pragma once

#include "ledgerbook/order_book.hpp"

#include <cstdint>
#include <vector>

namespace ledgerbook {

class HttpServer {
public:
    HttpServer(OrderBook& book, std::vector<Trade>& trades, std::uint16_t port);
    void run();

private:
    OrderBook& book_;
    std::vector<Trade>& trades_;
    std::uint16_t port_;
};

} // namespace ledgerbook
