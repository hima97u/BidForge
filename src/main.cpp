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
    GoodFillCancel,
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
            return make_shared<Order>(order_type, getOrderId(), getNewSide(), getNewPrice(), getNewQuantity());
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

int main() {
  

    return 0;
}
