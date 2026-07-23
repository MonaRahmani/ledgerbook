#include "ledgerbook/http_server.hpp"

#include "ledgerbook/csv.hpp"

#include <cerrno>
#include <cstring>
#include <iostream>
#include <netinet/in.h>
#include <sstream>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

namespace ledgerbook {
namespace {

const char* dashboard = R"HTML(<!doctype html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ledgerbook</title><style>body{font:15px system-ui,sans-serif;max-width:1000px;margin:32px auto;padding:0 20px;color:#202124;background:#f7f8fa}h1{margin-bottom:4px}p{color:#5f6368}.grid{display:grid;grid-template-columns:1fr 1fr;gap:20px}section,.card{background:#fff;border:1px solid #dadce0;border-radius:10px;padding:16px}h2{font-size:18px;margin:0 0 12px}table{width:100%;border-collapse:collapse}th,td{text-align:left;padding:8px;border-bottom:1px solid #eee}th{color:#5f6368;font-size:12px;text-transform:uppercase}.buy{color:#137333}.sell{color:#c5221f}.empty{color:#777;text-align:center}.meta{display:flex;gap:20px;margin:20px 0}.card{min-width:110px}.value{font-size:24px;font-weight:600}</style></head>
<body><h1>ledgerbook</h1><p>Live price-time-priority order book</p><div class="meta"><div class="card">Best bid<div id="bid" class="value buy">—</div></div><div class="card">Best ask<div id="ask" class="value sell">—</div></div><div class="card">Trades<div id="trade-count" class="value">0</div></div></div>
<div class="grid"><section><h2 class="buy">Bids</h2><table><thead><tr><th>Price</th><th>Quantity</th><th>Order</th></tr></thead><tbody id="bids"></tbody></table></section><section><h2 class="sell">Asks</h2><table><thead><tr><th>Price</th><th>Quantity</th><th>Order</th></tr></thead><tbody id="asks"></tbody></table></section></div>
<section style="margin-top:20px"><h2>Recent trades</h2><table><thead><tr><th>Price</th><th>Quantity</th><th>Buy</th><th>Sell</th><th>Time</th></tr></thead><tbody id="trades"></tbody></table></section>
<script>const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));function rows(a){return a.length?a.map(o=>`<tr><td>${esc(o.price)}</td><td>${o.quantity}</td><td>${esc(o.order_id)}</td></tr>`).join(''):'<tr><td colspan="3" class="empty">No resting orders</td></tr>'}async function refresh(){try{const[b,t]=await Promise.all([fetch('/api/orderbook'),fetch('/api/trades')]);const book=await b.json(),trades=await t.json();document.querySelector('#bids').innerHTML=rows(book.bids);document.querySelector('#asks').innerHTML=rows(book.asks);document.querySelector('#bid').textContent=book.bids[0]?.price||'—';document.querySelector('#ask').textContent=book.asks[0]?.price||'—';document.querySelector('#trade-count').textContent=trades.length;document.querySelector('#trades').innerHTML=trades.slice(-20).reverse().map(x=>`<tr><td>${esc(x.price)}</td><td>${x.quantity}</td><td>${esc(x.buy_order_id)}</td><td>${esc(x.sell_order_id)}</td><td>${esc(x.timestamp)}</td></tr>`).join('')||'<tr><td colspan="5" class="empty">No trades yet</td></tr>'}catch(e){console.error(e)}}refresh();setInterval(refresh,1000)</script></body></html>)HTML";

std::string json_escape(const std::string& value) {
    std::string out;
    for (const char c : value) {
        if (c == '"' || c == '\\') out += '\\';
        if (c == '\n') out += "\\n"; else if (c == '\r') out += "\\r"; else out += c;
    }
    return out;
}

std::string order_json(const Order& order) {
    std::ostringstream out;
    out << "{\"order_id\":\"" << json_escape(order.order_id) << "\",\"side\":\""
        << (order.side == Side::Buy ? "buy" : "sell") << "\",\"price\":\""
        << format_price_ticks(order.price_ticks) << "\",\"quantity\":" << order.quantity
        << ",\"timestamp\":\"" << json_escape(order.timestamp) << "\",\"order_type\":\""
        << (order.type == OrderType::Market ? "market" : "limit") << "\",\"time_in_force\":\""
        << (order.time_in_force == TimeInForce::ImmediateOrCancel ? "ioc" : "gtc") << "\"}";
    return out.str();
}

std::string trade_json(const Trade& trade) {
    std::ostringstream out;
    out << "{\"trade_id\":" << trade.trade_id << ",\"buy_order_id\":\""
        << json_escape(trade.buy_order_id) << "\",\"sell_order_id\":\""
        << json_escape(trade.sell_order_id) << "\",\"price\":\""
        << format_price_ticks(trade.price_ticks) << "\",\"quantity\":" << trade.quantity
        << ",\"timestamp\":\"" << json_escape(trade.timestamp) << "\"}";
    return out.str();
}

std::string error_json(const std::string& message) { return "{\"error\":\"" + json_escape(message) + "\"}"; }

std::string field(const std::string& body, const std::string& key) {
    const auto marker = "\"" + key + "\":";
    const auto start = body.find(marker);
    if (start == std::string::npos) throw std::invalid_argument("missing field: " + key);
    auto value = start + marker.size();
    if (body[value] == '"') {
        ++value; const auto end = body.find('"', value);
        if (end == std::string::npos) throw std::invalid_argument("invalid JSON string");
        return body.substr(value, end - value);
    }
    const auto end = body.find_first_of(",}", value);
    return body.substr(value, end == std::string::npos ? std::string::npos : end - value);
}

std::string optional_field(const std::string& body, const std::string& key, const std::string& default_value) {
    if (body.find("\"" + key + "\":") == std::string::npos) return default_value;
    return field(body, key);
}

Order parse_order_json(const std::string& body) {
    const auto side = field(body, "side");
    if (side != "buy" && side != "sell") throw std::invalid_argument("side must be buy or sell");
    std::size_t used = 0; const auto quantity_text = field(body, "quantity");
    const auto quantity = std::stoll(quantity_text, &used);
    if (used != quantity_text.size()) throw std::invalid_argument("invalid quantity");
    const auto type_text = optional_field(body, "order_type", "limit");
    const auto type = type_text == "market" ? OrderType::Market : type_text == "limit" ? OrderType::Limit : throw std::invalid_argument("order_type must be limit or market");
    const auto tif_text = optional_field(body, "time_in_force", type == OrderType::Market ? "ioc" : "gtc");
    const auto time_in_force = tif_text == "ioc" ? TimeInForce::ImmediateOrCancel : tif_text == "gtc" ? TimeInForce::GoodTilCancelled : throw std::invalid_argument("time_in_force must be gtc or ioc");
    const auto price_text = optional_field(body, "price", "");
    return {field(body, "order_id"), side == "buy" ? Side::Buy : Side::Sell,
            type == OrderType::Market && price_text.empty() ? 0 : parse_price_ticks(price_text), quantity, field(body, "timestamp"), 0, type, time_in_force};
}

std::string response(const std::string& status, const std::string& type, const std::string& body) {
    std::ostringstream out;
    out << "HTTP/1.1 " << status << "\r\nContent-Type: " << type << "\r\nContent-Length: "
        << body.size() << "\r\nConnection: close\r\n\r\n" << body;
    return out.str();
}

std::string handle_request(const std::string& request, OrderBook& book, std::vector<Trade>& trades) {
    const auto line_end = request.find("\r\n"); std::istringstream line(request.substr(0, line_end));
    std::string method, path, version; line >> method >> path >> version;
    const auto body_start = request.find("\r\n\r\n");
    const auto body = body_start == std::string::npos ? std::string{} : request.substr(body_start + 4);
    try {
        if (method == "GET" && path == "/") return response("200 OK", "text/html; charset=utf-8", dashboard);
        if (method == "GET" && path == "/api/orderbook") {
            const auto snapshot = book.snapshot(); std::ostringstream out; out << "{\"bids\":[";
            for (std::size_t i = 0; i < snapshot.buys.size(); ++i) { if (i) out << ','; out << order_json(snapshot.buys[i]); }
            out << "],\"asks\":[";
            for (std::size_t i = 0; i < snapshot.sells.size(); ++i) { if (i) out << ','; out << order_json(snapshot.sells[i]); }
            out << "]}"; return response("200 OK", "application/json", out.str());
        }
        if (method == "GET" && path == "/api/trades") {
            std::ostringstream out; out << '[';
            for (std::size_t i = 0; i < trades.size(); ++i) { if (i) out << ','; out << trade_json(trades[i]); }
            out << ']'; return response("200 OK", "application/json", out.str());
        }
        if (method == "POST" && path == "/api/orders") {
            auto new_trades = book.add_order(parse_order_json(body));
            trades.insert(trades.end(), new_trades.begin(), new_trades.end());
            std::ostringstream out; out << "{\"trades\":[";
            for (std::size_t i = 0; i < new_trades.size(); ++i) { if (i) out << ','; out << trade_json(new_trades[i]); }
            out << "]}"; return response("201 Created", "application/json", out.str());
        }
        const std::string prefix = "/api/orders/";
        if (method == "DELETE" && path.compare(0, prefix.size(), prefix) == 0) {
            if (book.cancel_order(path.substr(prefix.size()))) return response("200 OK", "application/json", "{\"cancelled\":true}");
            return response("404 Not Found", "application/json", error_json("active order not found"));
        }
        return response("404 Not Found", "application/json", error_json("route not found"));
    } catch (const std::exception& error) {
        return response("400 Bad Request", "application/json", error_json(error.what()));
    }
}

} // namespace

HttpServer::HttpServer(OrderBook& book, std::vector<Trade>& trades, std::uint16_t port)
    : book_(book), trades_(trades), port_(port) {}

void HttpServer::run() {
    const int server = socket(AF_INET, SOCK_STREAM, 0);
    if (server < 0) throw std::runtime_error(std::strerror(errno));
    int reuse = 1; setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    sockaddr_in address{}; address.sin_family = AF_INET; address.sin_addr.s_addr = INADDR_ANY; address.sin_port = htons(port_);
    if (bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0 || listen(server, 16) < 0) {
        close(server); throw std::runtime_error(std::strerror(errno));
    }
    std::cout << "ledgerbook dashboard listening on http://localhost:" << port_ << '\n';
    while (true) {
        const int client = accept(server, nullptr, nullptr); if (client < 0) continue;
        std::string request; char buffer[4096]; ssize_t received;
        do { received = recv(client, buffer, sizeof(buffer), 0); if (received > 0) request.append(buffer, received); }
        while (received == static_cast<ssize_t>(sizeof(buffer)) && request.find("\r\n\r\n") == std::string::npos);
        const auto divider = request.find("\r\n\r\n"); const auto body_start = divider == std::string::npos ? request.size() : divider + 4;
        const auto length_marker = request.find("Content-Length: ");
        if (length_marker != std::string::npos) {
            const auto end = request.find("\r\n", length_marker); const auto length = std::stoul(request.substr(length_marker + 16, end - length_marker - 16));
            while (request.size() < body_start + length) { received = recv(client, buffer, sizeof(buffer), 0); if (received <= 0) break; request.append(buffer, received); }
        }
        const auto result = handle_request(request, book_, trades_); send(client, result.data(), result.size(), 0); close(client);
    }
}

} // namespace ledgerbook
