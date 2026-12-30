#include "BidForge.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>
#include <iomanip>
#include <iostream>
#include <memory>
#include <random>
#include <vector>

namespace
{
using Clock = std::chrono::steady_clock;
constexpr std::uint64_t seed = 0xB1DF0A9ULL;
constexpr std::size_t orderCount = 100000;

struct OrderInput
{
    Price price;
    Quantity quantity;
};

std::uint64_t percentile(const std::vector<std::uint64_t>& sortedLatencies, std::size_t percent)
{
    const std::size_t rank = (sortedLatencies.size() * percent + 99) / 100;
    return sortedLatencies[rank - 1];
}

void measure(
    const char* name,
    const std::function<void(std::size_t)>& operation)
{
    std::vector<std::uint64_t> latencies(orderCount);
    const auto totalStart = Clock::now();
    for (std::size_t i = 0; i < orderCount; ++i)
    {
        const auto start = Clock::now();
        operation(i);
        const auto finish = Clock::now();
        latencies[i] = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(finish - start).count());
    }
    const auto totalFinish = Clock::now();

    std::sort(latencies.begin(), latencies.end());
    const double seconds = std::chrono::duration<double>(totalFinish - totalStart).count();
    const double ordersPerSecond = static_cast<double>(orderCount) / seconds;

    std::cout << std::left << std::setw(8) << name
              << " orders/sec=" << std::fixed << std::setprecision(0) << ordersPerSecond
              << " p50=" << percentile(latencies, 50) << " ns"
              << " p99=" << percentile(latencies, 99) << " ns\n";
}
}

int main()
{
    std::mt19937_64 random(seed);
    std::uniform_int_distribution<int> priceDistribution(95, 105);
    std::uniform_int_distribution<int> quantityDistribution(1, 10);

    std::vector<OrderInput> addInputs;
    std::vector<OrderInput> restingAskInputs;
    std::vector<OrderId> cancelIds;
    addInputs.reserve(orderCount);
    restingAskInputs.reserve(orderCount);
    cancelIds.reserve(orderCount);

    for (std::size_t i = 0; i < orderCount; ++i)
    {
        addInputs.push_back(OrderInput{
            static_cast<Price>(priceDistribution(random)),
            static_cast<Quantity>(quantityDistribution(random))});
        restingAskInputs.push_back(OrderInput{
            static_cast<Price>(priceDistribution(random)), 1});
        cancelIds.push_back(static_cast<OrderId>(i + 1));
    }
    std::shuffle(cancelIds.begin(), cancelIds.end(), random);

    std::vector<OrderPointer> addOrders;
    std::vector<OrderPointer> matchOrders;
    addOrders.reserve(orderCount);
    matchOrders.reserve(orderCount);
    for (std::size_t i = 0; i < orderCount; ++i)
    {
        addOrders.push_back(std::make_shared<Order>(
            static_cast<OrderId>(i + 1),
            Side::Buy,
            addInputs[i].price,
            addInputs[i].quantity,
            OrderType::GoodTillCancel));
        matchOrders.push_back(std::make_shared<Order>(
            static_cast<OrderId>(orderCount + i + 1),
            Side::Buy,
            0,
            1,
            OrderType::Market));
    }

    std::cout << "BidForge order book benchmark\n"
              << "seed=" << seed << " operations=" << orderCount << '\n';

    BidForge addBook;
    measure("add", [&](std::size_t i)
    {
        addBook.addOrder(addOrders[i]);
    });

    BidForge cancelBook;
    for (std::size_t i = 0; i < orderCount; ++i)
    {
        cancelBook.addOrder(std::make_shared<Order>(
            cancelIds[i],
            Side::Buy,
            100,
            1,
            OrderType::GoodTillCancel));
    }
    measure("cancel", [&](std::size_t i)
    {
        cancelBook.cancelOrder(cancelIds[i]);
    });

    BidForge matchBook;
    for (std::size_t i = 0; i < orderCount; ++i)
    {
        matchBook.addOrder(std::make_shared<Order>(
            static_cast<OrderId>(i + 1),
            Side::Sell,
            restingAskInputs[i].price,
            restingAskInputs[i].quantity,
            OrderType::GoodTillCancel));
    }
    measure("match", [&](std::size_t i)
    {
        matchBook.addOrder(matchOrders[i]);
    });

    return 0;
}
