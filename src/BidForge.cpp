#include "BidForge.h"

#include <algorithm>
#include <iterator>
#include <stdexcept>

using namespace std;

OrderBookLevelInfos::OrderBookLevelInfos(const LevelInfos& bids, const LevelInfos& asks)
{
    this->bids_ = bids;
    this->asks_ = asks;
}

const LevelInfos& OrderBookLevelInfos::getBids() const
{
    return bids_;
}

const LevelInfos& OrderBookLevelInfos::getAsks() const
{
    return asks_;
}

Order::Order(OrderId order_id, Side side, Price price, Quantity quantity, OrderType order_type)
{
    this->order_id_ = order_id;
    this->side_ = side;
    this->price_ = price;
    this->initialQuantity_ = quantity;
    this->remainingQuantity_ = quantity;
    this->order_type_ = order_type;
}

OrderId Order::getOrderId() const
{
    return order_id_;
}

Side Order::getSide() const
{
    return side_;
}

Price Order::getPrice() const
{
    return price_;
}

OrderType Order::getOrderType() const
{
    return order_type_;
}

Quantity Order::getInitialQuantity() const
{
    return initialQuantity_;
}

Quantity Order::getRemainingQuantity() const
{
    return remainingQuantity_;
}

void Order::fill(Quantity quantity)
{
    if (quantity > getRemainingQuantity())
    {
        throw invalid_argument("Fill quantity exceeds remaining quantity");
    }
    remainingQuantity_ -= quantity;
}

void Order::reduceRemainingQuantity(Quantity newRemaining)
{
    if (newRemaining > remainingQuantity_)
    {
        throw invalid_argument("Reduction cannot increase quantity");
    }
    initialQuantity_ -= remainingQuantity_ - newRemaining;
    remainingQuantity_ = newRemaining;
}

OrderModify::OrderModify(OrderId order_id, Price new_price, Side new_side, Quantity new_quantity)
{
    this->order_id_ = order_id;
    this->new_price_ = new_price;
    this->new_side_ = new_side;
    this->new_quantity_ = new_quantity;
}

OrderId OrderModify::getOrderId() const
{
    return order_id_;
}

Price OrderModify::getNewPrice() const
{
    return new_price_;
}

Quantity OrderModify::getNewQuantity() const
{
    return new_quantity_;
}

Side OrderModify::getNewSide() const
{
    return new_side_;
}

OrderPointer OrderModify::ToOrderPointer(OrderType order_type) const
{
    return make_shared<Order>(getOrderId(), getNewSide(), getNewPrice(), getNewQuantity(), order_type);
}

Trade::Trade(const TradeInfo& bidTrade_, const TradeInfo& askTrade_)
{
    this->bidTrade_ = bidTrade_;
    this->askTrade_ = askTrade_;
}

const TradeInfo& Trade::getBidTrade() const
{
    return bidTrade_;
}

const TradeInfo& Trade::getAskTrade() const
{
    return askTrade_;
}

bool BidForge::canMatch(Side side, Price price, OrderType orderType) const
{
    if (side == Side::Buy)
    {
        if (asks_.empty())
        {
            return false;
        }

        if (orderType == OrderType::Market)
        {
            return true;
        }

        const auto& bestAsk = *asks_.begin();
        return price >= bestAsk.first;
    }

    if (side == Side::Sell)
    {
        if (bids_.empty())
        {
            return false;
        }

        if (orderType == OrderType::Market)
        {
            return true;
        }

        const auto& bestBid = *bids_.begin();
        return price <= bestBid.first;
    }

    return false;
}

bool BidForge::canFullyMatch(Side side, Price limitPrice, Quantity quantity) const
{
    Quantity quantityNeeded = quantity;

    if (side == Side::Buy)
    {
        for (const auto& [price, ordersAtPrice] : asks_)
        {
            if (price > limitPrice)
            {
                break;
            }

            for (const auto& restingOrder : ordersAtPrice)
            {
                const Quantity available = restingOrder->getRemainingQuantity();
                if (available >= quantityNeeded)
                {
                    return true;
                }
                quantityNeeded -= available;
            }
        }
    }
    else if (side == Side::Sell)
    {
        for (const auto& [price, ordersAtPrice] : bids_)
        {
            if (price < limitPrice)
            {
                break;
            }

            for (const auto& restingOrder : ordersAtPrice)
            {
                const Quantity available = restingOrder->getRemainingQuantity();
                if (available >= quantityNeeded)
                {
                    return true;
                }
                quantityNeeded -= available;
            }
        }
    }

    return false;
}

Trades BidForge::MatchOrders(const OrderPointer& incomingOrder)
{
    Trades trades;

    while (incomingOrder->getRemainingQuantity() > 0 &&
           canMatch(
               incomingOrder->getSide(),
               incomingOrder->getPrice(),
               incomingOrder->getOrderType()))
    {
        const bool incomingIsBuy = incomingOrder->getSide() == Side::Buy;
        OrderPointers* restingOrders = nullptr;
        if (incomingIsBuy)
        {
            restingOrders = &asks_.begin()->second;
        }
        else
        {
            restingOrders = &bids_.begin()->second;
        }

        const auto restingOrder = restingOrders->front();
        const Quantity tradedQuantity = min(
            incomingOrder->getRemainingQuantity(),
            restingOrder->getRemainingQuantity());
        const Price tradePrice = restingOrder->getPrice();

        incomingOrder->fill(tradedQuantity);
        restingOrder->fill(tradedQuantity);

        if (incomingIsBuy)
        {
            trades.emplace_back(
                TradeInfo{incomingOrder->getOrderId(), tradePrice, tradedQuantity},
                TradeInfo{restingOrder->getOrderId(), tradePrice, tradedQuantity});
        }
        else
        {
            trades.emplace_back(
                TradeInfo{restingOrder->getOrderId(), tradePrice, tradedQuantity},
                TradeInfo{incomingOrder->getOrderId(), tradePrice, tradedQuantity});
        }

        if (restingOrder->getRemainingQuantity() == 0)
        {
            orders_.erase(restingOrder->getOrderId());
            restingOrders->pop_front();
            if (restingOrders->empty())
            {
                if (incomingIsBuy)
                {
                    asks_.erase(tradePrice);
                }
                else
                {
                    bids_.erase(tradePrice);
                }
            }
        }
    }

    return trades;
}

Trades BidForge::addOrder(OrderPointer order)
{
    if (!order || order->getRemainingQuantity() == 0 ||
        orders_.find(order->getOrderId()) != orders_.end())
    {
        return {};
    }

    const bool fillAndKill = order->getOrderType() == OrderType::FillAndKill;
    const bool fillOrKill = order->getOrderType() == OrderType::FillOrKill;
    const bool market = order->getOrderType() == OrderType::Market;
    if (fillAndKill &&
        !canMatch(order->getSide(), order->getPrice(), order->getOrderType()))
    {
        return {};
    }
    if (fillOrKill &&
        !canFullyMatch(order->getSide(), order->getPrice(), order->getRemainingQuantity()))
    {
        return {};
    }

    Trades trades = MatchOrders(order);
    if (!fillAndKill && !fillOrKill && !market && order->getRemainingQuantity() > 0)
    {
        if (order->getSide() == Side::Buy)
        {
            auto& ordersAtPrice = bids_[order->getPrice()];
            ordersAtPrice.push_back(order);
            orders_.emplace(
                order->getOrderId(),
                OrderEntry{order, prev(ordersAtPrice.end())});
        }
        else
        {
            auto& ordersAtPrice = asks_[order->getPrice()];
            ordersAtPrice.push_back(order);
            orders_.emplace(
                order->getOrderId(),
                OrderEntry{order, prev(ordersAtPrice.end())});
        }
    }

    return trades;
}

void BidForge::cancelOrder(OrderId orderId)
{
    const auto orderIt = orders_.find(orderId);
    if (orderIt == orders_.end())
    {
        return;
    }

    const auto order = orderIt->second.order_;
    if (order->getSide() == Side::Buy)
    {
        const auto levelIt = bids_.find(order->getPrice());
        if (levelIt != bids_.end())
        {
            levelIt->second.erase(orderIt->second.location_);
            if (levelIt->second.empty())
            {
                bids_.erase(levelIt);
            }
        }
    }
    else
    {
        const auto levelIt = asks_.find(order->getPrice());
        if (levelIt != asks_.end())
        {
            levelIt->second.erase(orderIt->second.location_);
            if (levelIt->second.empty())
            {
                asks_.erase(levelIt);
            }
        }
    }

    orders_.erase(orderIt);
}

Trades BidForge::modifyOrder(const OrderModify& orderModify)
{
    const auto orderIt = orders_.find(orderModify.getOrderId());
    if (orderIt == orders_.end())
    {
        return {};
    }

    const OrderPointer order = orderIt->second.order_;
    if (orderModify.getNewQuantity() == 0)
    {
        cancelOrder(orderModify.getOrderId());
        return {};
    }

    if (orderModify.getNewSide() == order->getSide() &&
        orderModify.getNewPrice() == order->getPrice() &&
        orderModify.getNewQuantity() <= order->getRemainingQuantity())
    {
        order->reduceRemainingQuantity(orderModify.getNewQuantity());
        return {};
    }

    const OrderType orderType = order->getOrderType();
    cancelOrder(orderModify.getOrderId());
    return addOrder(orderModify.ToOrderPointer(orderType));
}

std::size_t BidForge::size() const
{
    return orders_.size();
}

OrderBookLevelInfos BidForge::getOrderInfos() const
{
    LevelInfos bidInfos;
    for (const auto& [price, ordersAtPrice] : bids_)
    {
        Quantity totalQuantity = 0;
        for (const auto& order : ordersAtPrice)
        {
            totalQuantity += order->getRemainingQuantity();
        }
        bidInfos.push_back(LevelInfo{price, totalQuantity});
    }

    LevelInfos askInfos;
    for (const auto& [price, ordersAtPrice] : asks_)
    {
        Quantity totalQuantity = 0;
        for (const auto& order : ordersAtPrice)
        {
            totalQuantity += order->getRemainingQuantity();
        }
        askInfos.push_back(LevelInfo{price, totalQuantity});
    }

    return OrderBookLevelInfos(bidInfos, askInfos);
}
