#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <unordered_map>
#include <vector>

enum class OrderType
{
    GoodTillCancel,
    FillAndKill,
    FillOrKill,
    Market
};

enum class Side
{
    Buy,
    Sell
};

using Price = std::int32_t;
using Quantity = std::uint32_t;
using OrderId = std::uint64_t;

struct LevelInfo
{
    Price price_;
    Quantity quantity_;
};

using LevelInfos = std::vector<LevelInfo>;

class OrderBookLevelInfos
{
public:
    OrderBookLevelInfos(const LevelInfos& bids, const LevelInfos& asks);

    const LevelInfos& getBids() const;
    const LevelInfos& getAsks() const;

private:
    LevelInfos bids_;
    LevelInfos asks_;
};

class Order
{
public:
    Order(OrderId order_id, Side side, Price price, Quantity quantity, OrderType order_type);

    OrderId getOrderId() const;
    Side getSide() const;
    Price getPrice() const;
    OrderType getOrderType() const;
    Quantity getInitialQuantity() const;
    Quantity getRemainingQuantity() const;
    void fill(Quantity quantity);
    void reduceRemainingQuantity(Quantity newRemaining);

private:
    OrderId order_id_;
    Side side_;
    Price price_;
    Quantity initialQuantity_;
    Quantity remainingQuantity_;
    OrderType order_type_;
};

using OrderPointer = std::shared_ptr<Order>;
using OrderPointers = std::list<OrderPointer>;

class OrderModify
{
public:
    OrderModify(OrderId order_id, Price new_price, Side new_side, Quantity new_quantity);

    OrderId getOrderId() const;
    Price getNewPrice() const;
    Quantity getNewQuantity() const;
    Side getNewSide() const;
    OrderPointer ToOrderPointer(OrderType order_type) const;

private:
    OrderId order_id_;
    Price new_price_;
    Quantity new_quantity_;
    Side new_side_;
};

struct TradeInfo
{
    OrderId order_id_;
    Price price_;
    Quantity quantity_;
};

class Trade
{
public:
    Trade(const TradeInfo& bidTrade_, const TradeInfo& askTrade_);

    const TradeInfo& getBidTrade() const;
    const TradeInfo& getAskTrade() const;

private:
    TradeInfo bidTrade_;
    TradeInfo askTrade_;
};

using Trades = std::vector<Trade>;

class BidForge
{
private:
    struct OrderEntry
    {
        OrderPointer order_{nullptr};
        OrderPointers::iterator location_;
    };

    std::map<Price, OrderPointers, std::greater<Price>> bids_;
    std::map<Price, OrderPointers, std::less<Price>> asks_;
    std::unordered_map<OrderId, OrderEntry> orders_;

    bool canMatch(Side side, Price price, OrderType orderType) const;
    bool canFullyMatch(Side side, Price limitPrice, Quantity quantity) const;
    Trades MatchOrders(const OrderPointer& incomingOrder);

public:
    Trades addOrder(OrderPointer order);
    void cancelOrder(OrderId orderId);
    Trades modifyOrder(const OrderModify& orderModify);
    std::size_t size() const;
    OrderBookLevelInfos getOrderInfos() const;
};
