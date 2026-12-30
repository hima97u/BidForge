#include "BidForge.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace
{
struct ReferenceOrder
{
    OrderId id;
    Side side;
    Price price;
    Quantity initialQuantity;
    Quantity remainingQuantity;
    OrderType type;
};

struct ReferenceTrade
{
    TradeInfo bid;
    TradeInfo ask;
};

class ReferenceBook
{
public:
    std::vector<ReferenceTrade> add(ReferenceOrder incoming)
    {
        if (incoming.remainingQuantity == 0 || contains(incoming.id))
        {
            return {};
        }

        if (incoming.type == OrderType::FillAndKill && !hasMatch(incoming))
        {
            return {};
        }
        if (incoming.type == OrderType::FillOrKill &&
            availableQuantity(incoming) < incoming.remainingQuantity)
        {
            return {};
        }

        std::vector<ReferenceTrade> trades;
        while (incoming.remainingQuantity > 0)
        {
            const std::size_t restingIndex = bestMatchIndex(incoming);
            if (restingIndex == orders_.size())
            {
                break;
            }

            ReferenceOrder& resting = orders_[restingIndex];
            const Quantity traded = std::min(incoming.remainingQuantity, resting.remainingQuantity);
            const Price executionPrice = resting.price;
            incoming.remainingQuantity -= traded;
            resting.remainingQuantity -= traded;

            if (incoming.side == Side::Buy)
            {
                trades.push_back(ReferenceTrade{
                    TradeInfo{incoming.id, executionPrice, traded},
                    TradeInfo{resting.id, executionPrice, traded}});
            }
            else
            {
                trades.push_back(ReferenceTrade{
                    TradeInfo{resting.id, executionPrice, traded},
                    TradeInfo{incoming.id, executionPrice, traded}});
            }

            if (resting.remainingQuantity == 0)
            {
                orders_.erase(orders_.begin() + static_cast<std::ptrdiff_t>(restingIndex));
            }
        }

        if (incoming.type == OrderType::GoodTillCancel && incoming.remainingQuantity > 0)
        {
            orders_.push_back(incoming);
        }

        return trades;
    }

    void cancel(OrderId id)
    {
        const auto orderIt = std::find_if(
            orders_.begin(), orders_.end(),
            [id](const ReferenceOrder& order) { return order.id == id; });
        if (orderIt != orders_.end())
        {
            orders_.erase(orderIt);
        }
    }

    std::vector<ReferenceTrade> modify(
        OrderId id, Price price, Side side, Quantity newRemaining)
    {
        const auto orderIt = std::find_if(
            orders_.begin(), orders_.end(),
            [id](const ReferenceOrder& order) { return order.id == id; });
        if (orderIt == orders_.end())
        {
            return {};
        }

        if (newRemaining == 0)
        {
            orders_.erase(orderIt);
            return {};
        }

        if (side == orderIt->side &&
            price == orderIt->price &&
            newRemaining <= orderIt->remainingQuantity)
        {
            orderIt->initialQuantity -= orderIt->remainingQuantity - newRemaining;
            orderIt->remainingQuantity = newRemaining;
            return {};
        }

        const OrderType originalType = orderIt->type;
        orders_.erase(orderIt);
        return add(ReferenceOrder{id, side, price, newRemaining, newRemaining, originalType});
    }

    std::size_t size() const
    {
        return orders_.size();
    }

    LevelInfos bids() const
    {
        return levels(Side::Buy);
    }

    LevelInfos asks() const
    {
        return levels(Side::Sell);
    }

private:
    std::vector<ReferenceOrder> orders_;

    bool contains(OrderId id) const
    {
        return std::any_of(
            orders_.begin(), orders_.end(),
            [id](const ReferenceOrder& order) { return order.id == id; });
    }

    bool eligible(const ReferenceOrder& incoming, const ReferenceOrder& resting) const
    {
        if (incoming.side == resting.side)
        {
            return false;
        }
        if (incoming.type == OrderType::Market)
        {
            return true;
        }
        return incoming.side == Side::Buy
            ? incoming.price >= resting.price
            : incoming.price <= resting.price;
    }

    std::size_t bestMatchIndex(const ReferenceOrder& incoming) const
    {
        std::size_t bestIndex = orders_.size();
        for (std::size_t i = 0; i < orders_.size(); ++i)
        {
            if (!eligible(incoming, orders_[i]))
            {
                continue;
            }
            if (bestIndex == orders_.size())
            {
                bestIndex = i;
                continue;
            }

            const Price candidatePrice = orders_[i].price;
            const Price currentBestPrice = orders_[bestIndex].price;
            const bool betterPrice = incoming.side == Side::Buy
                ? candidatePrice < currentBestPrice
                : candidatePrice > currentBestPrice;
            if (betterPrice)
            {
                bestIndex = i;
            }
        }
        return bestIndex;
    }

    bool hasMatch(const ReferenceOrder& incoming) const
    {
        return bestMatchIndex(incoming) != orders_.size();
    }

    std::uint64_t availableQuantity(const ReferenceOrder& incoming) const
    {
        std::uint64_t available = 0;
        for (const ReferenceOrder& resting : orders_)
        {
            if (eligible(incoming, resting))
            {
                available += resting.remainingQuantity;
            }
        }
        return available;
    }

    LevelInfos levels(Side side) const
    {
        if (side == Side::Buy)
        {
            std::map<Price, Quantity, std::greater<Price>> totals;
            for (const ReferenceOrder& order : orders_)
            {
                if (order.side == side)
                {
                    totals[order.price] += order.remainingQuantity;
                }
            }

            LevelInfos result;
            for (const auto& [price, quantity] : totals)
            {
                result.push_back(LevelInfo{price, quantity});
            }
            return result;
        }

        std::map<Price, Quantity, std::less<Price>> totals;
        for (const ReferenceOrder& order : orders_)
        {
            if (order.side == side)
            {
                totals[order.price] += order.remainingQuantity;
            }
        }

        LevelInfos result;
        for (const auto& [price, quantity] : totals)
        {
            result.push_back(LevelInfo{price, quantity});
        }
        return result;
    }
};

bool sameTradeInfo(const TradeInfo& left, const TradeInfo& right)
{
    return left.order_id_ == right.order_id_ &&
        left.price_ == right.price_ &&
        left.quantity_ == right.quantity_;
}

bool sameTrades(const Trades& actual, const std::vector<ReferenceTrade>& expected)
{
    if (actual.size() != expected.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < actual.size(); ++i)
    {
        if (!sameTradeInfo(actual[i].getBidTrade(), expected[i].bid) ||
            !sameTradeInfo(actual[i].getAskTrade(), expected[i].ask))
        {
            return false;
        }
    }
    return true;
}

bool sameLevels(const LevelInfos& actual, const LevelInfos& expected)
{
    if (actual.size() != expected.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < actual.size(); ++i)
    {
        if (actual[i].price_ != expected[i].price_ ||
            actual[i].quantity_ != expected[i].quantity_)
        {
            return false;
        }
    }
    return true;
}

std::string formatLevels(const LevelInfos& levels)
{
    std::ostringstream stream;
    stream << '[';
    for (std::size_t i = 0; i < levels.size(); ++i)
    {
        if (i != 0)
        {
            stream << ", ";
        }
        stream << levels[i].price_ << 'x' << levels[i].quantity_;
    }
    stream << ']';
    return stream.str();
}
}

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

TEST(BidForgeTests, ReducingAfterPartialFillKeepsFilledQuantityAccurate)
{
    BidForge book;
    auto buyOrder = std::make_shared<Order>(
        1, Side::Buy, 100, 10, OrderType::GoodTillCancel);
    book.addOrder(buyOrder);
    book.addOrder(std::make_shared<Order>(
        2, Side::Sell, 100, 4, OrderType::GoodTillCancel));

    book.modifyOrder(OrderModify(1, 100, Side::Buy, 3));

    EXPECT_EQ(buyOrder->getRemainingQuantity(), 3u);
    EXPECT_EQ(buyOrder->getInitialQuantity(), 7u);
}

TEST(BidForgeTests, PriceChangeThroughModifyCanCauseTrade)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(
        1, Side::Buy, 99, 3, OrderType::GoodTillCancel));
    book.addOrder(std::make_shared<Order>(
        2, Side::Sell, 100, 5, OrderType::GoodTillCancel));

    const Trades trades = book.modifyOrder(OrderModify(1, 100, Side::Buy, 3));
    const OrderBookLevelInfos infos = book.getOrderInfos();

    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades.front().getBidTrade().order_id_, 1u);
    EXPECT_EQ(trades.front().getAskTrade().order_id_, 2u);
    EXPECT_EQ(trades.front().getBidTrade().price_, 100);
    EXPECT_EQ(trades.front().getBidTrade().quantity_, 3u);
    ASSERT_EQ(infos.getAsks().size(), 1u);
    EXPECT_EQ(infos.getAsks().front().quantity_, 2u);
}

TEST(BidForgeTests, SideChangeThroughModifyMovesOrderToOtherSide)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(
        1, Side::Buy, 100, 5, OrderType::GoodTillCancel));

    const Trades trades = book.modifyOrder(OrderModify(1, 101, Side::Sell, 5));
    const OrderBookLevelInfos infos = book.getOrderInfos();

    EXPECT_TRUE(trades.empty());
    EXPECT_EQ(book.size(), 1u);
    EXPECT_TRUE(infos.getBids().empty());
    ASSERT_EQ(infos.getAsks().size(), 1u);
    EXPECT_EQ(infos.getAsks().front().price_, 101);
    EXPECT_EQ(infos.getAsks().front().quantity_, 5u);
}

TEST(BidForgeTests, FillAndKillWithoutPossibleMatchLeavesBookUnchanged)
{
    BidForge book;
    book.addOrder(std::make_shared<Order>(
        1, Side::Buy, 100, 5, OrderType::GoodTillCancel));

    const Trades trades = book.addOrder(std::make_shared<Order>(
        2, Side::Sell, 101, 3, OrderType::FillAndKill));
    const OrderBookLevelInfos infos = book.getOrderInfos();

    EXPECT_TRUE(trades.empty());
    EXPECT_EQ(book.size(), 1u);
    ASSERT_EQ(infos.getBids().size(), 1u);
    EXPECT_EQ(infos.getBids().front().price_, 100);
    EXPECT_EQ(infos.getBids().front().quantity_, 5u);
    EXPECT_TRUE(infos.getAsks().empty());
}

TEST(BidForgeTests, RandomOperationsMatchSimpleReferenceBook)
{
    constexpr std::uint64_t seed = 0xB1DF0A9ULL;
    constexpr std::size_t stepCount = 100000;
    std::mt19937_64 random(seed);
    std::uniform_int_distribution<int> operationDistribution(0, 2);
    std::uniform_int_distribution<int> idDistribution(1, 256);
    std::uniform_int_distribution<int> sideDistribution(0, 1);
    std::uniform_int_distribution<int> typeDistribution(0, 3);
    std::uniform_int_distribution<int> priceDistribution(90, 110);
    std::uniform_int_distribution<int> quantityDistribution(0, 15);

    const auto randomSide = [&]()
    {
        return sideDistribution(random) == 0 ? Side::Buy : Side::Sell;
    };
    const auto randomType = [&]()
    {
        switch (typeDistribution(random))
        {
        case 0:
            return OrderType::GoodTillCancel;
        case 1:
            return OrderType::FillAndKill;
        case 2:
            return OrderType::FillOrKill;
        default:
            return OrderType::Market;
        }
    };

    BidForge actualBook;
    ReferenceBook referenceBook;

    for (std::size_t step = 0; step < stepCount; ++step)
    {
        const int operation = operationDistribution(random);
        const OrderId id = static_cast<OrderId>(idDistribution(random));
        Trades actualTrades;
        std::vector<ReferenceTrade> expectedTrades;
        std::string operationDescription;

        if (operation == 0)
        {
            const Side side = randomSide();
            const Price price = static_cast<Price>(priceDistribution(random));
            const Quantity quantity = static_cast<Quantity>(quantityDistribution(random));
            const OrderType type = randomType();
            operationDescription = "add id=" + std::to_string(id);
            actualTrades = actualBook.addOrder(
                std::make_shared<Order>(id, side, price, quantity, type));
            expectedTrades = referenceBook.add(
                ReferenceOrder{id, side, price, quantity, quantity, type});
        }
        else if (operation == 1)
        {
            operationDescription = "cancel id=" + std::to_string(id);
            actualBook.cancelOrder(id);
            referenceBook.cancel(id);
        }
        else
        {
            const Side side = randomSide();
            const Price price = static_cast<Price>(priceDistribution(random));
            const Quantity quantity = static_cast<Quantity>(quantityDistribution(random));
            operationDescription = "modify id=" + std::to_string(id);
            actualTrades = actualBook.modifyOrder(OrderModify(id, price, side, quantity));
            expectedTrades = referenceBook.modify(id, price, side, quantity);
        }

        const OrderBookLevelInfos actualInfos = actualBook.getOrderInfos();
        const LevelInfos expectedBids = referenceBook.bids();
        const LevelInfos expectedAsks = referenceBook.asks();

        if (!sameTrades(actualTrades, expectedTrades))
        {
            FAIL() << "seed=" << seed << " step=" << step << " " << operationDescription
                   << ": trade mismatch (actual count=" << actualTrades.size()
                   << ", expected count=" << expectedTrades.size() << ')';
        }
        if (actualBook.size() != referenceBook.size())
        {
            FAIL() << "seed=" << seed << " step=" << step << " " << operationDescription
                   << ": size mismatch (actual=" << actualBook.size()
                   << ", expected=" << referenceBook.size() << ')';
        }
        if (!sameLevels(actualInfos.getBids(), expectedBids))
        {
            FAIL() << "seed=" << seed << " step=" << step << " " << operationDescription
                   << ": bid level mismatch (actual=" << formatLevels(actualInfos.getBids())
                   << ", expected=" << formatLevels(expectedBids) << ')';
        }
        if (!sameLevels(actualInfos.getAsks(), expectedAsks))
        {
            FAIL() << "seed=" << seed << " step=" << step << " " << operationDescription
                   << ": ask level mismatch (actual=" << formatLevels(actualInfos.getAsks())
                   << ", expected=" << formatLevels(expectedAsks) << ')';
        }
    }
}
