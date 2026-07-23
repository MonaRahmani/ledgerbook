#include "ledgerbook/csv.hpp"

#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace ledgerbook {
namespace {

std::vector<std::string> split_csv(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    bool quoted = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (c == '"') {
            if (quoted && i + 1 < line.size() && line[i + 1] == '"') { field += '"'; ++i; }
            else quoted = !quoted;
        } else if (c == ',' && !quoted) { fields.push_back(field); field.clear(); }
        else field += c;
    }
    if (quoted) throw std::runtime_error("unterminated CSV quote");
    fields.push_back(field);
    return fields;
}

std::string csv_escape(const std::string& value) {
    if (value.find_first_of(",\"") == std::string::npos) return value;
    std::string escaped = "\"";
    for (char c : value) escaped += c == '"' ? "\"\"" : std::string(1, c);
    return escaped + '"';
}

OrderType parse_order_type(const std::string& value) {
    if (value.empty() || value == "limit") return OrderType::Limit;
    if (value == "market") return OrderType::Market;
    throw std::runtime_error("order_type must be limit or market");
}

TimeInForce parse_time_in_force(const std::string& value) {
    if (value.empty() || value == "gtc") return TimeInForce::GoodTilCancelled;
    if (value == "ioc") return TimeInForce::ImmediateOrCancel;
    throw std::runtime_error("time_in_force must be gtc or ioc");
}

} // namespace

std::int64_t parse_price_ticks(const std::string& value) {
    try {
        std::size_t used = 0;
        const auto dot = value.find('.');
        const auto whole = dot == std::string::npos ? value : value.substr(0, dot);
        auto fraction = dot == std::string::npos ? "" : value.substr(dot + 1);
        if (whole.empty() || fraction.size() > 8) throw std::invalid_argument("bad price");
        fraction.append(8 - fraction.size(), '0');
        const auto major = std::stoll(whole, &used);
        if (used != whole.size() || fraction.find_first_not_of("0123456789") != std::string::npos)
            throw std::invalid_argument("bad price");
        const auto minor = fraction.empty() ? 0 : std::stoll(fraction);
        return major * 100000000LL + minor;
    } catch (...) { throw std::invalid_argument("invalid price: " + value); }
}

std::string format_price_ticks(std::int64_t ticks) {
    std::ostringstream out;
    out << (ticks / 100000000LL) << '.' << std::setw(8) << std::setfill('0') << (ticks % 100000000LL);
    auto result = out.str();
    while (result.back() == '0') result.pop_back();
    if (result.back() == '.') result.pop_back();
    return result;
}

std::vector<Order> read_orders_csv(const std::string& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("cannot open orders file: " + path);
    std::string line;
    if (!std::getline(input, line)) throw std::runtime_error("orders file is empty");
    const auto header = split_csv(line);
    const bool extended = header == std::vector<std::string>{"order_id", "side", "price", "quantity", "timestamp", "order_type", "time_in_force"};
    if (!extended && header != std::vector<std::string>{"order_id", "side", "price", "quantity", "timestamp"})
        throw std::runtime_error("orders CSV header must contain the standard five columns, optionally followed by order_type,time_in_force");
    std::vector<Order> orders;
    std::uint64_t sequence = 0;
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        const auto fields = split_csv(line);
        if (fields.size() != (extended ? 7u : 5u)) throw std::runtime_error("orders CSV row does not match its header");
        Side side;
        if (fields[1] == "buy") side = Side::Buy;
        else if (fields[1] == "sell") side = Side::Sell;
        else throw std::runtime_error("side must be buy or sell");
        std::int64_t quantity;
        try { std::size_t used = 0; quantity = std::stoll(fields[3], &used); if (used != fields[3].size()) throw std::invalid_argument("bad quantity"); }
        catch (...) { throw std::invalid_argument("invalid quantity: " + fields[3]); }
        const auto type = extended ? parse_order_type(fields[5]) : OrderType::Limit;
        const auto time_in_force = extended ? parse_time_in_force(fields[6]) : TimeInForce::GoodTilCancelled;
        const auto price = type == OrderType::Market && fields[2].empty() ? 0 : parse_price_ticks(fields[2]);
        orders.push_back({fields[0], side, price, quantity, fields[4], sequence++, type, time_in_force});
    }
    return orders;
}

void write_trades_csv(const std::string& path, const std::vector<Trade>& trades) {
    std::ofstream output(path);
    if (!output) throw std::runtime_error("cannot open trades file: " + path);
    output << "trade_id,buy_order_id,sell_order_id,price,quantity,timestamp\n";
    for (const auto& trade : trades) {
        output << trade.trade_id << ',' << csv_escape(trade.buy_order_id) << ','
               << csv_escape(trade.sell_order_id) << ',' << format_price_ticks(trade.price_ticks)
               << ',' << trade.quantity << ',' << csv_escape(trade.timestamp) << '\n';
    }
}

} // namespace ledgerbook
