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

Orders must have this header:

```csv
order_id,side,price,quantity,timestamp
```

Orders are processed in file order. Within a price level, the earlier timestamp has priority; input order breaks timestamp ties. Prices support up to 8 decimal places. Each trade executes at the resting order's price and is written as:

```csv
trade_id,buy_order_id,sell_order_id,price,quantity,timestamp
```
