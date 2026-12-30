# BidForge

BidForge is a small C++17 limit order book and matching engine. It supports
buy and sell orders, matches crossing orders by price and then time priority,
and reports trades at the resting order's price.

The project started by following the Coding Jesus order book tutorial.

## Order types

- **GoodTillCancel**: matches available crossing orders; any unfilled quantity
  rests in the book until it is filled or canceled.
- **FillAndKill**: if it can match, trades as much as possible immediately;
  any unfilled quantity is discarded. It never rests.
- **FillOrKill**: first checks that the full quantity can trade within the
  limit price. If not, it leaves the book unchanged; if so, it trades fully.
- **Market**: matches immediately at the best available prices without a
  limit. Any unfilled quantity is discarded, and the order never rests.

## Build

Configure and build Release with CMake:

```powershell
cmake -S . -B build
cmake --build build --config Release
```

Run the demo:

```powershell
.\build\Release\BidForge.exe
```

## Tests

GoogleTest is fetched by CMake at the pinned release tag `v1.14.0`. Run the
test suite with CTest:

```powershell
ctest --test-dir build -C Release --output-on-failure
```

## Benchmark

Build and run the separate benchmark executable:

```powershell
cmake --build build --config Release --target BidForgeBench
.\build\Release\BidForgeBench.exe
```

See [BENCHMARKS.md](BENCHMARKS.md) for recorded baseline and allocator
experiment measurements.

## Design and complexity

The book stores bid and ask price levels in ordered maps. Each level contains
a FIFO list of orders, preserving time priority at that price. An unordered
map from order ID to the order and its list position supports cancellation.

Let `P` be the number of price levels, `K` the number of resting orders
consumed by a match, and `R` the number of price levels emptied by that match:

- **Add/match:** ordered-map insertion or level removal costs `O(log P)`;
  matching work is `O(K + R log P)`. Order-ID map operations are average
  `O(1)`. A FillOrKill order additionally scans eligible resting orders to
  check available quantity before matching.
- **Cancel:** `O(log P)` on average, including finding/removing its price
  level when the level becomes empty; ID lookup is average `O(1)`.

## Known limitations

- The order book is single-threaded.
- There is no self-trade prevention.
- Orders are exposed through mutable shared pointers. Callers can invoke
  `fill` or `reduceRemainingQuantity` directly; changing an order outside
  the book can make the book's tracked quantity inconsistent.
