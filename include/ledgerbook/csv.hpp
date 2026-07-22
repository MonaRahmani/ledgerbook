#pragma once

#include "ledgerbook/types.hpp"

#include <string>
#include <vector>

namespace ledgerbook {

std::vector<Order> read_orders_csv(const std::string& path);
void write_trades_csv(const std::string& path, const std::vector<Trade>& trades);
std::int64_t parse_price_ticks(const std::string& value);
std::string format_price_ticks(std::int64_t ticks);

} // namespace ledgerbook
