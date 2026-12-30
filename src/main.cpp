    #include <algorithm>
    #include <cmath>
    #include <cstdint>
    #include <deque>
    #include <iostream>
    #include <limits>
    #include <map>
    #include <memory>
    #include <optional>
    #include <queue>
    #include <stdexcept>
    #include <string>
    #include <unordered_map>
    #include <unordered_set>
    #include <utility>
    #include <vector>
    #include <list>

    using namespace std;



    enum class OrderType
    {
        GoodTillCancel,
        FillAndKill

    };

    enum class Side
    {
        Buy,
        Sell
    };

    using Price = int32_t;
    using Quantity = uint32_t;
    using OrderId = uint64_t;


    struct LevelInfo
    {
        Price price_;
        Quantity quantity_;
    };

    using LevelInfos = vector<LevelInfo>;

    class OrderBookLevelInfos
    {
        public:
            OrderBookLevelInfos(const LevelInfos& bids, const LevelInfos& asks)
            {
                this->bids_ = bids;
                this->asks_ = asks;
            }

            const LevelInfos& getBids() const
            {
                return bids_;
            }
            const LevelInfos& getAsks() const
            {
                return asks_;
            }

        private:
            LevelInfos bids_;
            LevelInfos asks_;
    };


    class Order
    {
        public:
            Order(OrderId order_id, Side side, Price price, Quantity quantity, OrderType order_type)
                {
                    this->order_id_ = order_id;
                    this->side_ = side;
                    this->price_ = price;
                    this->initialQuantity_ = quantity;
                    this->remainingQuantity_ = quantity;
                    this->order_type_ = order_type;
                }

            OrderId getOrderId() const
            {
                return order_id_;
            }
            Side getSide() const
            {
                return side_;
            }
            Price getPrice() const
            {
                return price_;
            }
            OrderType getOrderType() const
            {
                return order_type_;
            }
            Quantity getInitialQuantity() const
            {
                return initialQuantity_;
            }
            Quantity getRemainingQuantity() const
            {
                return remainingQuantity_;
            }


            void fill(Quantity quantity)
            {
                if (quantity > getRemainingQuantity())
                {
                    throw invalid_argument("Fill quantity exceeds remaining quantity");
                }
                remainingQuantity_ -= quantity;
            }

        private:
            OrderId order_id_;
            Side side_;
            Price price_;
            Quantity initialQuantity_;
            Quantity remainingQuantity_;
            OrderType order_type_;

    };

    using OrderPointer = shared_ptr<Order>;
    using OrderPointers = list<OrderPointer>;

    class OrderModify
    {
        public:
            OrderModify(OrderId order_id, Price new_price, Side new_side, Quantity new_quantity)
                {
                    this->order_id_ = order_id;
                    this->new_price_ = new_price;
                    this->new_side_ = new_side;
                    this->new_quantity_ = new_quantity;
                }

            OrderId getOrderId() const
            {
                return order_id_;
            }
            Price getNewPrice() const
            {
                return new_price_;
            }
            Quantity getNewQuantity() const
            {
                return new_quantity_;
            }
            Side getNewSide() const
            {
                return new_side_;
            }

            OrderPointer ToOrderPointer(OrderType order_type) const
            {
                return make_shared<Order>(getOrderId(), getNewSide(), getNewPrice(), getNewQuantity(), order_type);
            }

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
            Trade(const TradeInfo& bidTrade_, const TradeInfo& askTrade_)
                {
                    this->bidTrade_ = bidTrade_;
                    this->askTrade_ = askTrade_;
                }

            const TradeInfo& getBidTrade() const
            {
                return bidTrade_;
            }
            const TradeInfo& getAskTrade() const
            {
                return askTrade_;
            }
        private:
            TradeInfo bidTrade_;
            TradeInfo askTrade_;

    };

    using Trades = vector<Trade>;

    class BidForge
    {
        private:
            struct OrderEntry
            {
                OrderPointer order_{nullptr};
                OrderPointers::iterator location_;
            };

            map<Price , OrderPointers , greater<Price>> bids_;
            map<Price , OrderPointers , less<Price>> asks_;
            unordered_map<OrderId , OrderEntry> orders_;

            bool canMatch(Side side, Price price) const
            {
                if (side == Side::Buy)
                {
                    if (asks_.empty())
                    {
                        return false;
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

                    const auto& bestBid = *bids_.begin();
                    return price <= bestBid.first;
                }

                return false;
            }

            Trades MatchOrders(const OrderPointer& incomingOrder)
            {
                Trades trades;

                while (incomingOrder->getRemainingQuantity() > 0 &&
                       canMatch(incomingOrder->getSide(), incomingOrder->getPrice()))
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

        public:
            Trades addOrder(OrderPointer order)
            {
                if (!order || order->getRemainingQuantity() == 0 ||
                    orders_.find(order->getOrderId()) != orders_.end())
                {
                    return {};
                }

                const bool fillAndKill = order->getOrderType() == OrderType::FillAndKill;
                if (fillAndKill && !canMatch(order->getSide(), order->getPrice()))
                {
                    return {};
                }

                Trades trades = MatchOrders(order);
                if (!fillAndKill && order->getRemainingQuantity() > 0)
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

            void cancelOrder(OrderId orderId)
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

            Trades modifyOrder(const OrderModify& orderModify)
            {
                const auto orderIt = orders_.find(orderModify.getOrderId());
                if (orderIt == orders_.end())
                {
                    return {};
                }

                const OrderType orderType = orderIt->second.order_->getOrderType();
                cancelOrder(orderModify.getOrderId());
                return addOrder(orderModify.ToOrderPointer(orderType));
            }

            size_t size() const
            {
                return orders_.size();
            }

            OrderBookLevelInfos getOrderInfos() const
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

    };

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
