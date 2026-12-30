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

TEST(BidForgeTests, MarketBuyConsumesBestAsksFirstAtRestingPrices)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(1, Side::Sell, 100, 5, OrderType::GoodTillCancel));
    book.addOrder(std::make_shared<Order>(2, Side::Sell, 101, 5, OrderType::GoodTillCancel));

    const Trades trades = book.addOrder(
        std::make_shared<Order>(3, Side::Buy, 0, 8, OrderType::Market));
    const OrderBookLevelInfos infos = book.getOrderInfos();

    ASSERT_EQ(trades.size(), 2u);
    EXPECT_EQ(trades[0].getAskTrade().price_, 100);
    EXPECT_EQ(trades[0].getBidTrade().price_, 100);
    EXPECT_EQ(trades[0].getBidTrade().quantity_, 5u);
    EXPECT_EQ(trades[1].getAskTrade().price_, 101);
    EXPECT_EQ(trades[1].getBidTrade().price_, 101);
    EXPECT_EQ(trades[1].getBidTrade().quantity_, 3u);
    EXPECT_EQ(book.size(), 1u);
    ASSERT_EQ(infos.getAsks().size(), 1u);
    EXPECT_EQ(infos.getAsks().front().price_, 101);
    EXPECT_EQ(infos.getAsks().front().quantity_, 2u);
}

TEST(BidForgeTests, MarketSellConsumesBestBidsFirstAtRestingPrices)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(1, Side::Buy, 101, 5, OrderType::GoodTillCancel));
    book.addOrder(std::make_shared<Order>(2, Side::Buy, 100, 5, OrderType::GoodTillCancel));

    const Trades trades = book.addOrder(
        std::make_shared<Order>(3, Side::Sell, 0, 8, OrderType::Market));
    const OrderBookLevelInfos infos = book.getOrderInfos();

    ASSERT_EQ(trades.size(), 2u);
    EXPECT_EQ(trades[0].getBidTrade().price_, 101);
    EXPECT_EQ(trades[0].getAskTrade().price_, 101);
    EXPECT_EQ(trades[0].getAskTrade().quantity_, 5u);
    EXPECT_EQ(trades[1].getBidTrade().price_, 100);
    EXPECT_EQ(trades[1].getAskTrade().price_, 100);
    EXPECT_EQ(trades[1].getAskTrade().quantity_, 3u);
    EXPECT_EQ(book.size(), 1u);
    ASSERT_EQ(infos.getBids().size(), 1u);
    EXPECT_EQ(infos.getBids().front().price_, 100);
    EXPECT_EQ(infos.getBids().front().quantity_, 2u);
}

TEST(BidForgeTests, MarketOrdersDoNothingWhenOppositeSideIsEmpty)
{
    BidForge buyBook;
    buyBook.addOrder(std::make_shared<Order>(1, Side::Buy, 100, 5, OrderType::GoodTillCancel));
    const Trades marketBuyTrades = buyBook.addOrder(
        std::make_shared<Order>(2, Side::Buy, 0, 5, OrderType::Market));

    BidForge sellBook;
    sellBook.addOrder(std::make_shared<Order>(3, Side::Sell, 100, 5, OrderType::GoodTillCancel));
    const Trades marketSellTrades = sellBook.addOrder(
        std::make_shared<Order>(4, Side::Sell, 0, 5, OrderType::Market));

    EXPECT_TRUE(marketBuyTrades.empty());
    EXPECT_EQ(buyBook.size(), 1u);
    EXPECT_TRUE(buyBook.getOrderInfos().getAsks().empty());
    EXPECT_TRUE(marketSellTrades.empty());
    EXPECT_EQ(sellBook.size(), 1u);
    EXPECT_TRUE(sellBook.getOrderInfos().getBids().empty());
}

TEST(BidForgeTests, MarketOrderLargerThanBookDropsUnfilledQuantity)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(1, Side::Sell, 100, 5, OrderType::GoodTillCancel));
    book.addOrder(std::make_shared<Order>(2, Side::Sell, 101, 5, OrderType::GoodTillCancel));

    const Trades trades = book.addOrder(
        std::make_shared<Order>(3, Side::Buy, 0, 12, OrderType::Market));
    const OrderBookLevelInfos infos = book.getOrderInfos();

    ASSERT_EQ(trades.size(), 2u);
    EXPECT_EQ(trades[0].getBidTrade().quantity_, 5u);
    EXPECT_EQ(trades[1].getBidTrade().quantity_, 5u);
    EXPECT_EQ(book.size(), 0u);
    EXPECT_TRUE(infos.getBids().empty());
    EXPECT_TRUE(infos.getAsks().empty());
}

TEST(BidForgeTests, FillOrKillBuyChecksLiquidityWithinLimitBeforeMatching)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(1, Side::Sell, 100, 5, OrderType::GoodTillCancel));
    book.addOrder(std::make_shared<Order>(2, Side::Sell, 101, 5, OrderType::GoodTillCancel));

    const Trades rejectedTrades = book.addOrder(
        std::make_shared<Order>(3, Side::Buy, 101, 11, OrderType::FillOrKill));
    const OrderBookLevelInfos afterRejectedOrder = book.getOrderInfos();

    EXPECT_TRUE(rejectedTrades.empty());
    EXPECT_EQ(book.size(), 2u);
    ASSERT_EQ(afterRejectedOrder.getAsks().size(), 2u);
    EXPECT_EQ(afterRejectedOrder.getAsks()[0].price_, 100);
    EXPECT_EQ(afterRejectedOrder.getAsks()[0].quantity_, 5u);
    EXPECT_EQ(afterRejectedOrder.getAsks()[1].price_, 101);
    EXPECT_EQ(afterRejectedOrder.getAsks()[1].quantity_, 5u);

    const Trades filledTrades = book.addOrder(
        std::make_shared<Order>(4, Side::Buy, 101, 10, OrderType::FillOrKill));

    ASSERT_EQ(filledTrades.size(), 2u);
    EXPECT_EQ(filledTrades[0].getAskTrade().price_, 100);
    EXPECT_EQ(filledTrades[0].getBidTrade().quantity_, 5u);
    EXPECT_EQ(filledTrades[1].getAskTrade().price_, 101);
    EXPECT_EQ(filledTrades[1].getBidTrade().quantity_, 5u);
    EXPECT_EQ(book.size(), 0u);

    BidForge limitedBook;
    limitedBook.addOrder(
        std::make_shared<Order>(5, Side::Sell, 100, 5, OrderType::GoodTillCancel));
    limitedBook.addOrder(
        std::make_shared<Order>(6, Side::Sell, 101, 5, OrderType::GoodTillCancel));

    const Trades limitedTrades = limitedBook.addOrder(
        std::make_shared<Order>(7, Side::Buy, 100, 6, OrderType::FillOrKill));
    const OrderBookLevelInfos afterLimitReject = limitedBook.getOrderInfos();

    EXPECT_TRUE(limitedTrades.empty());
    EXPECT_EQ(limitedBook.size(), 2u);
    ASSERT_EQ(afterLimitReject.getAsks().size(), 2u);
    EXPECT_EQ(afterLimitReject.getAsks()[0].quantity_, 5u);
    EXPECT_EQ(afterLimitReject.getAsks()[1].quantity_, 5u);
}

TEST(BidForgeTests, FillOrKillSellChecksLiquidityWithinLimitBeforeMatching)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(1, Side::Buy, 101, 5, OrderType::GoodTillCancel));
    book.addOrder(std::make_shared<Order>(2, Side::Buy, 100, 5, OrderType::GoodTillCancel));

    const Trades rejectedTrades = book.addOrder(
        std::make_shared<Order>(3, Side::Sell, 100, 11, OrderType::FillOrKill));
    const OrderBookLevelInfos afterRejectedOrder = book.getOrderInfos();

    EXPECT_TRUE(rejectedTrades.empty());
    EXPECT_EQ(book.size(), 2u);
    ASSERT_EQ(afterRejectedOrder.getBids().size(), 2u);
    EXPECT_EQ(afterRejectedOrder.getBids()[0].price_, 101);
    EXPECT_EQ(afterRejectedOrder.getBids()[0].quantity_, 5u);
    EXPECT_EQ(afterRejectedOrder.getBids()[1].price_, 100);
    EXPECT_EQ(afterRejectedOrder.getBids()[1].quantity_, 5u);

    const Trades filledTrades = book.addOrder(
        std::make_shared<Order>(4, Side::Sell, 100, 10, OrderType::FillOrKill));

    ASSERT_EQ(filledTrades.size(), 2u);
    EXPECT_EQ(filledTrades[0].getBidTrade().price_, 101);
    EXPECT_EQ(filledTrades[0].getAskTrade().quantity_, 5u);
    EXPECT_EQ(filledTrades[1].getBidTrade().price_, 100);
    EXPECT_EQ(filledTrades[1].getAskTrade().quantity_, 5u);
    EXPECT_EQ(book.size(), 0u);

    BidForge limitedBook;
    limitedBook.addOrder(
        std::make_shared<Order>(5, Side::Buy, 101, 5, OrderType::GoodTillCancel));
    limitedBook.addOrder(
        std::make_shared<Order>(6, Side::Buy, 100, 5, OrderType::GoodTillCancel));

    const Trades limitedTrades = limitedBook.addOrder(
        std::make_shared<Order>(7, Side::Sell, 101, 6, OrderType::FillOrKill));
    const OrderBookLevelInfos afterLimitReject = limitedBook.getOrderInfos();

    EXPECT_TRUE(limitedTrades.empty());
    EXPECT_EQ(limitedBook.size(), 2u);
    ASSERT_EQ(afterLimitReject.getBids().size(), 2u);
    EXPECT_EQ(afterLimitReject.getBids()[0].quantity_, 5u);
    EXPECT_EQ(afterLimitReject.getBids()[1].quantity_, 5u);
}

TEST(BidForgeTests, ReducingOrderQuantityKeepsItsQueuePosition)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(1, Side::Buy, 100, 10, OrderType::GoodTillCancel));
    book.addOrder(std::make_shared<Order>(2, Side::Buy, 100, 10, OrderType::GoodTillCancel));

    book.modifyOrder(OrderModify(1, 100, Side::Buy, 4));
    const Trades trades = book.addOrder(
        std::make_shared<Order>(3, Side::Sell, 100, 4, OrderType::GoodTillCancel));

    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades.front().getBidTrade().order_id_, 1u);
    EXPECT_EQ(trades.front().getBidTrade().quantity_, 4u);
    const OrderBookLevelInfos infos = book.getOrderInfos();
    ASSERT_EQ(infos.getBids().size(), 1u);
    EXPECT_EQ(infos.getBids().front().quantity_, 10u);
}

TEST(BidForgeTests, IncreasingOrderQuantityMovesItToBackOfQueue)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(1, Side::Buy, 100, 10, OrderType::GoodTillCancel));
    book.addOrder(std::make_shared<Order>(2, Side::Buy, 100, 10, OrderType::GoodTillCancel));

    book.modifyOrder(OrderModify(1, 100, Side::Buy, 12));
    const Trades trades = book.addOrder(
        std::make_shared<Order>(3, Side::Sell, 100, 4, OrderType::GoodTillCancel));

    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades.front().getBidTrade().order_id_, 2u);
    EXPECT_EQ(trades.front().getBidTrade().quantity_, 4u);
    const OrderBookLevelInfos infos = book.getOrderInfos();
    ASSERT_EQ(infos.getBids().size(), 1u);
    EXPECT_EQ(infos.getBids().front().quantity_, 18u);
}

TEST(BidForgeTests, ZeroQuantityModificationCancelsOnlyThatOrder)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(1, Side::Buy, 100, 10, OrderType::GoodTillCancel));
    book.addOrder(std::make_shared<Order>(2, Side::Buy, 100, 10, OrderType::GoodTillCancel));

    book.modifyOrder(OrderModify(1, 100, Side::Buy, 0));
    const OrderBookLevelInfos infos = book.getOrderInfos();

    EXPECT_EQ(book.size(), 1u);
    ASSERT_EQ(infos.getBids().size(), 1u);
    EXPECT_EQ(infos.getBids().front().quantity_, 10u);
}

TEST(BidForgeTests, ReducingPartiallyFilledOrderSetsNewRemainingQuantity)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(1, Side::Buy, 100, 10, OrderType::GoodTillCancel));
    book.addOrder(std::make_shared<Order>(2, Side::Buy, 100, 10, OrderType::GoodTillCancel));
    book.addOrder(std::make_shared<Order>(3, Side::Sell, 100, 4, OrderType::GoodTillCancel));

    book.modifyOrder(OrderModify(1, 100, Side::Buy, 3));
    const OrderBookLevelInfos reducedInfos = book.getOrderInfos();
    ASSERT_EQ(reducedInfos.getBids().size(), 1u);
    EXPECT_EQ(reducedInfos.getBids().front().quantity_, 13u);

    const Trades trades = book.addOrder(
        std::make_shared<Order>(4, Side::Sell, 100, 4, OrderType::GoodTillCancel));

    ASSERT_EQ(trades.size(), 2u);
    EXPECT_EQ(trades[0].getBidTrade().order_id_, 1u);
    EXPECT_EQ(trades[0].getBidTrade().quantity_, 3u);
    EXPECT_EQ(trades[1].getBidTrade().order_id_, 2u);
    EXPECT_EQ(trades[1].getBidTrade().quantity_, 1u);
    const OrderBookLevelInfos afterTrades = book.getOrderInfos();
    ASSERT_EQ(afterTrades.getBids().size(), 1u);
    EXPECT_EQ(afterTrades.getBids().front().quantity_, 9u);
}

TEST(BidForgeTests, ModifyingUnknownOrderDoesNothing)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(1, Side::Buy, 100, 10, OrderType::GoodTillCancel));

    const Trades trades = book.modifyOrder(OrderModify(999, 101, Side::Buy, 5));
    const OrderBookLevelInfos infos = book.getOrderInfos();

    EXPECT_TRUE(trades.empty());
    EXPECT_EQ(book.size(), 1u);
    ASSERT_EQ(infos.getBids().size(), 1u);
    EXPECT_EQ(infos.getBids().front().price_, 100);
    EXPECT_EQ(infos.getBids().front().quantity_, 10u);
}
