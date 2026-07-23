# ledgerbook

`ledgerbook` is a small price-time-priority order matching engine written in C++17.

## Build and test

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Run

```sh
./build/ledgerbook orders.csv trades.csv
```

Start the live REST API and dashboard on port 8080:

```sh
./build/ledgerbook --server 8080
```

Open <http://localhost:8080>. The dashboard refreshes every second. The API exposes `GET /api/orderbook`, `GET /api/trades`, `POST /api/orders`, and `DELETE /api/orders/{order_id}`. New orders use JSON such as `{"order_id":"b1","side":"buy","price":"100.00","quantity":10,"timestamp":"2024-01-01T00:00:00Z"}`. The server keeps state in memory and starts with an empty book.

Orders must have this header:

```csv
order_id,side,price,quantity,timestamp
```

Orders are processed in file order. Within a price level, the earlier timestamp has priority; input order breaks timestamp ties. Prices support up to 8 decimal places. Each trade executes at the resting order's price and is written as:

```csv
trade_id,buy_order_id,sell_order_id,price,quantity,timestamp
```
