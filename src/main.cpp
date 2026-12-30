#include "BidForge.h"

#include <iostream>
#include <memory>

int main()
{
    BidForge orderBook;
    orderBook.addOrder(std::make_shared<Order>(
        1, Side::Buy, 100, 10, OrderType::GoodTillCancel));
    const Trades trades = orderBook.addOrder(std::make_shared<Order>(
        2, Side::Sell, 100, 4, OrderType::GoodTillCancel));

    std::cout << "BidForge demo created " << trades.size() << " trade(s).\n";
    if (!trades.empty())
    {
        std::cout << "Traded quantity: " << trades.front().getBidTrade().quantity_ << '\n';
    }

    return 0;
}
