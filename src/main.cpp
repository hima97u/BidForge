#include "BidForge.h"

#include <iostream>
#include <memory>
#include <string>

using namespace std;

int main()
{
    bool allPassed = true;
    const auto check = [&allPassed](const string& name, bool passed)
    {
        cout << (passed ? "PASS: " : "FAIL: ") << name << '\n';
        allPassed = allPassed && passed;
    };

    BidForge partialFillBook;
    auto buyOrder = make_shared<Order>(1, Side::Buy, 100, 10, OrderType::GoodTillCancel);
    partialFillBook.addOrder(buyOrder);
    const Trades partialFillTrades = partialFillBook.addOrder(
        make_shared<Order>(2, Side::Sell, 100, 4, OrderType::GoodTillCancel));
    check(
        "buy 100x10 and sell 100x4 produce one trade of 4",
        partialFillTrades.size() == 1 &&
            partialFillTrades.front().getBidTrade().quantity_ == 4 &&
            partialFillTrades.front().getAskTrade().quantity_ == 4);
    check("buy order has 6 remaining", buyOrder->getRemainingQuantity() == 6);

    partialFillBook.cancelOrder(1);
    const auto emptyInfos = partialFillBook.getOrderInfos();
    check(
        "canceling the remaining buy leaves the book empty",
        partialFillBook.size() == 0 &&
            emptyInfos.getBids().empty() &&
            emptyInfos.getAsks().empty());

    BidForge nonCrossingBook;
    nonCrossingBook.addOrder(
        make_shared<Order>(3, Side::Buy, 99, 1, OrderType::GoodTillCancel));
    const Trades nonCrossingTrades = nonCrossingBook.addOrder(
        make_shared<Order>(4, Side::Sell, 100, 1, OrderType::GoodTillCancel));
    const auto nonCrossingInfos = nonCrossingBook.getOrderInfos();
    check(
        "buy 99 and sell 100 do not trade and both rest",
        nonCrossingTrades.empty() &&
            nonCrossingBook.size() == 2 &&
            nonCrossingInfos.getBids().size() == 1 &&
            nonCrossingInfos.getAsks().size() == 1);

    BidForge fillAndKillBook;
    fillAndKillBook.addOrder(
        make_shared<Order>(5, Side::Sell, 100, 4, OrderType::GoodTillCancel));
    const Trades fillAndKillTrades = fillAndKillBook.addOrder(
        make_shared<Order>(6, Side::Buy, 100, 10, OrderType::FillAndKill));
    const auto fillAndKillInfos = fillAndKillBook.getOrderInfos();
    check(
        "FillAndKill partially fills and leaves no orders resting",
        fillAndKillTrades.size() == 1 &&
            fillAndKillTrades.front().getBidTrade().quantity_ == 4 &&
            fillAndKillBook.size() == 0 &&
            fillAndKillInfos.getBids().empty() &&
            fillAndKillInfos.getAsks().empty());

    return allPassed ? 0 : 1;
}
