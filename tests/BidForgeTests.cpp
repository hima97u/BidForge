#include "BidForge.h"

#include <gtest/gtest.h>

#include <memory>

TEST(BidForgeTests, PartiallyFillsRestingBuy)
{
    BidForge book;
    auto buyOrder = std::make_shared<Order>(1, Side::Buy, 100, 10, OrderType::GoodTillCancel);
    book.addOrder(buyOrder);

    const Trades trades = book.addOrder(
        std::make_shared<Order>(2, Side::Sell, 100, 4, OrderType::GoodTillCancel));

    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades.front().getBidTrade().quantity_, 4u);
    EXPECT_EQ(trades.front().getAskTrade().quantity_, 4u);
    EXPECT_EQ(buyOrder->getRemainingQuantity(), 6u);
}

TEST(BidForgeTests, CancelingRemainingBuyLeavesBookEmpty)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(1, Side::Buy, 100, 10, OrderType::GoodTillCancel));
    book.addOrder(std::make_shared<Order>(2, Side::Sell, 100, 4, OrderType::GoodTillCancel));

    book.cancelOrder(1);
    const OrderBookLevelInfos infos = book.getOrderInfos();

    EXPECT_EQ(book.size(), 0u);
    EXPECT_TRUE(infos.getBids().empty());
    EXPECT_TRUE(infos.getAsks().empty());
}

TEST(BidForgeTests, NonCrossingOrdersRestOnBothSides)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(1, Side::Buy, 99, 1, OrderType::GoodTillCancel));

    const Trades trades = book.addOrder(
        std::make_shared<Order>(2, Side::Sell, 100, 1, OrderType::GoodTillCancel));
    const OrderBookLevelInfos infos = book.getOrderInfos();

    EXPECT_TRUE(trades.empty());
    EXPECT_EQ(book.size(), 2u);
    EXPECT_EQ(infos.getBids().size(), 1u);
    EXPECT_EQ(infos.getAsks().size(), 1u);
}

TEST(BidForgeTests, FillAndKillDiscardsUnfilledQuantity)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(1, Side::Sell, 100, 4, OrderType::GoodTillCancel));

    const Trades trades = book.addOrder(
        std::make_shared<Order>(2, Side::Buy, 100, 10, OrderType::FillAndKill));
    const OrderBookLevelInfos infos = book.getOrderInfos();

    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades.front().getBidTrade().quantity_, 4u);
    EXPECT_EQ(book.size(), 0u);
    EXPECT_TRUE(infos.getBids().empty());
    EXPECT_TRUE(infos.getAsks().empty());
}

TEST(BidForgeTests, MatchesOrdersAtSamePriceInTimePriority)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(1, Side::Sell, 100, 4, OrderType::GoodTillCancel));
    book.addOrder(std::make_shared<Order>(2, Side::Sell, 100, 4, OrderType::GoodTillCancel));

    const Trades trades = book.addOrder(
        std::make_shared<Order>(3, Side::Buy, 100, 6, OrderType::GoodTillCancel));

    ASSERT_EQ(trades.size(), 2u);
    EXPECT_EQ(trades[0].getAskTrade().order_id_, 1u);
    EXPECT_EQ(trades[0].getAskTrade().quantity_, 4u);
    EXPECT_EQ(trades[1].getAskTrade().order_id_, 2u);
    EXPECT_EQ(trades[1].getAskTrade().quantity_, 2u);
}

TEST(BidForgeTests, CancelingUnknownIdDoesNothing)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(1, Side::Buy, 100, 5, OrderType::GoodTillCancel));

    book.cancelOrder(999);
    const OrderBookLevelInfos infos = book.getOrderInfos();

    EXPECT_EQ(book.size(), 1u);
    ASSERT_EQ(infos.getBids().size(), 1u);
    EXPECT_EQ(infos.getBids().front().quantity_, 5u);
}

TEST(BidForgeTests, DuplicateActiveIdIsIgnored)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(1, Side::Buy, 100, 10, OrderType::GoodTillCancel));

    const Trades duplicateTrades = book.addOrder(
        std::make_shared<Order>(1, Side::Sell, 100, 4, OrderType::GoodTillCancel));
    const OrderBookLevelInfos infos = book.getOrderInfos();

    EXPECT_TRUE(duplicateTrades.empty());
    EXPECT_EQ(book.size(), 1u);
    ASSERT_EQ(infos.getBids().size(), 1u);
    EXPECT_EQ(infos.getBids().front().quantity_, 10u);
    EXPECT_TRUE(infos.getAsks().empty());
}
