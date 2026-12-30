# BidForge benchmarks

**Environment:** Intel Core i5-12450H, 8 GB RAM, Windows, MSVC Release.

## Earlier 5-run results

These are the medians from an earlier run, with 100,000 operations per run.

| Variant | Operation | Orders/sec | p50 latency | p99 latency |
| --- | --- | ---: | ---: | ---: |
| Baseline | Add | 2,342,667 | 200 ns | 900 ns |
| Baseline | Cancel | 3,643,585 | 200 ns | 700 ns |
| Baseline | Match | 1,810,325 | 500 ns | 1,100 ns |
| `std::pmr::unsynchronized_pool_resource` experiment | Add | 2,235,666 | 200 ns | 1,700 ns |
| `std::pmr::unsynchronized_pool_resource` experiment | Cancel | 3,438,293 | 200 ns | 800 ns |
| `std::pmr::unsynchronized_pool_resource` experiment | Match | 2,050,105 | 400 ns | 1,200 ns |

## 15-run results

These are the median, minimum, and maximum across 15 alternating runs of each
version, with 100,000 operations per run. Raw results are in
`benchmark-results.csv` in the pool-experiment worktree.

| Version | Operation | Orders/sec median | min | max | p50 median (ns) | min | max | p99 median (ns) | min | max |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Baseline | Add | 2,325,197 | 1,678,686 | 2,863,344 | 200 | 200 | 300 | 800 | 700 | 1,200 |
| Baseline | Cancel | 3,262,079 | 2,662,393 | 3,866,617 | 200 | 200 | 300 | 700 | 600 | 800 |
| Baseline | Match | 1,564,815 | 1,417,641 | 1,854,476 | 500 | 500 | 600 | 1,300 | 1,100 | 1,500 |
| Pool | Add | 2,913,532 | 2,026,084 | 3,465,880 | 200 | 200 | 300 | 1,000 | 700 | 1,400 |
| Pool | Cancel | 3,440,055 | 1,933,376 | 4,311,478 | 200 | 200 | 400 | 700 | 600 | 1,200 |
| Pool | Match | 1,925,332 | 1,261,514 | 2,230,570 | 400 | 400 | 700 | 1,000 | 900 | 2,700 |

Over 15 alternating runs the result was inconclusive: run-to-run ranges
overlapped. The larger add p99 seen in the 5-run test did not repeat at
that size. The pool was not adopted. It covered the price-level lists,
price maps and order ID map, not Order objects.
