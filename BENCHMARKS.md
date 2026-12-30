# BidForge benchmarks

Measurements are the median of five runs of the fixed-seed benchmark, with
100,000 operations per run.

**Environment:** Intel Core i5-12450H, 8 GB RAM, Windows, MSVC Release.

| Variant | Operation | Orders/sec | p50 latency | p99 latency |
| --- | --- | ---: | ---: | ---: |
| Baseline | Add | 2,342,667 | 200 ns | 900 ns |
| Baseline | Cancel | 3,643,585 | 200 ns | 700 ns |
| Baseline | Match | 1,810,325 | 500 ns | 1,100 ns |
| `std::pmr::unsynchronized_pool_resource` experiment | Add | 2,235,666 | 200 ns | 1,700 ns |
| `std::pmr::unsynchronized_pool_resource` experiment | Cancel | 3,438,293 | 200 ns | 800 ns |
| `std::pmr::unsynchronized_pool_resource` experiment | Match | 2,050,105 | 400 ns | 1,200 ns |

The median add p99 got worse with no clear throughput gain, so the pool was
not kept.
