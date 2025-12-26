

#include <memory>
#include <unordered_map>
#include <vector>
#include <mutex>
#include <algorithm>
#include <optional>
#include <stdexcept>

#include "../../Interfaces/Services/IMarketService.h"
#include "../../Core/Entities/Order.h"
#include "../../Core/Entities/Trade.h"

namespace TradeSphere
{
    namespace BusinessLogic
    {
        namespace Services
        {

            using TradeSphere::Interfaces::Services::CancelOrderResult;
            using TradeSphere::Interfaces::Services::IMarketService;
            using TradeSphere::Interfaces::Services::MarketEvent;
            using TradeSphere::Interfaces::Services::MarketEventHandler;
            using TradeSphere::Interfaces::Services::MarketResult;
            using TradeSphere::Interfaces::Services::MarketSnapshot;
            using TradeSphere::Interfaces::Services::OrderBookView;
            using TradeSphere::Interfaces::Services::PlaceOrderResult;
            using TradeSphere::Interfaces::Services::SimulationConfig;
            using TradeSphere::Interfaces::Services::SubscriptionToken;

            using TradeSphere::Core::Entities::Order;
            using TradeSphere::Core::Entities::Trade;

            namespace
            {
                bool PriceMatch(const Order &buy, const Order &sell)
                {
                    return buy.Price() >= sell.Price();
                }
            }

            class MarketService final : public IMarketService
            {
            public:
                MarketService() = default;
                ~MarketService() override = default;

                MarketResult StartSession(const SimulationConfig &) override
                {
                    sessionActive_ = true;
                    return MarketResult::Ok();
                }

                MarketResult EndSession() override
                {
                    sessionActive_ = false;
                    return MarketResult::Ok();
                }

                bool IsSessionActive() const override
                {
                    return sessionActive_;
                }

                std::int64_t Now() const override
                {
                    return currentTs_;
                }

                PlaceOrderResult PlaceOrder(const Order &order) override
                {
                    std::lock_guard<std::mutex> lock(mu_);

                    PlaceOrderResult res;

                    try
                    {
                        order.Validate();

                        if (order.IsBuy())
                            buyBook_[order.Symbol()].push_back(order);
                        else
                            sellBook_[order.Symbol()].push_back(order);

                        Match(order.Symbol());

                        res.accepted = true;
                        res.orderId = order.Id();
                        return res;
                    }
                    catch (...)
                    {
                        res.accepted = false;
                        res.orderId = 0;
                        return res;
                    }
                }

                CancelOrderResult CancelOrder(
                    std::int64_t orderId,
                    std::int64_t /*timestamp*/) override
                {
                    std::lock_guard<std::mutex> lock(mu_);

                    for (auto &kv : buyBook_)
                    {
                        auto &v = kv.second;
                        auto it = std::remove_if(
                            v.begin(), v.end(),
                            [&](const Order &o)
                            { return o.Id() == orderId; });

                        if (it != v.end())
                        {
                            v.erase(it, v.end());
                            return CancelOrderResult::Cancelled();
                        }
                    }

                    for (auto &kv : sellBook_)
                    {
                        auto &v = kv.second;
                        auto it = std::remove_if(
                            v.begin(), v.end(),
                            [&](const Order &o)
                            { return o.Id() == orderId; });

                        if (it != v.end())
                        {
                            v.erase(it, v.end());
                            return CancelOrderResult::Cancelled();
                        }
                    }

                    return CancelOrderResult{};
                }

                std::optional<Order> GetOrderById(std::int64_t) const override
                {
                    return std::nullopt;
                }

                std::vector<Order>
                GetActiveOrdersBySymbol(const std::string &symbol) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    std::vector<Order> out;

                    auto itB = buyBook_.find(symbol);
                    if (itB != buyBook_.end())
                        out.insert(out.end(), itB->second.begin(), itB->second.end());

                    auto itS = sellBook_.find(symbol);
                    if (itS != sellBook_.end())
                        out.insert(out.end(), itS->second.begin(), itS->second.end());

                    return out;
                }

                std::vector<Trade> GetAllTrades() const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return trades_;
                }

                // --------------------------------------------------------
                // Market data
                // --------------------------------------------------------
                std::optional<double> LastPrice(const std::string &symbol) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    auto it = lastPrice_.find(symbol);
                    if (it == lastPrice_.end())
                        return std::nullopt;
                    return it->second;
                }

                std::optional<double> BestBid(const std::string &) const override
                {
                    return std::nullopt;
                }

                std::optional<double> BestAsk(const std::string &) const override
                {
                    return std::nullopt;
                }

                MarketSnapshot GetSnapshot() const override
                {
                    return MarketSnapshot{};
                }

                OrderBookView GetOrderBook(
                    const std::string &,
                    std::size_t) const override
                {
                    return OrderBookView{};
                }

                MarketResult Step(std::int64_t ts) override
                {
                    currentTs_ = ts;
                    return MarketResult::Ok();
                }

                SubscriptionToken Subscribe(MarketEventHandler) override
                {
                    return SubscriptionToken{0};
                }

                MarketResult Unsubscribe(SubscriptionToken) override
                {
                    return MarketResult::Ok();
                }

                std::vector<MarketEvent>
                GetRecentEvents(std::size_t) const override
                {
                    return {};
                }

                MarketResult Reset() override
                {
                    Clear();
                    return MarketResult::Ok();
                }

                MarketResult ClearEvents() override
                {
                    return MarketResult::Ok();
                }

                void Clear()
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    buyBook_.clear();
                    sellBook_.clear();
                    trades_.clear();
                    lastPrice_.clear();
                }

            private:
                void Match(const std::string &symbol)
                {
                    auto &buys = buyBook_[symbol];
                    auto &sells = sellBook_[symbol];

                    std::sort(buys.begin(), buys.end(),
                              [](const Order &a, const Order &b)
                              { return a.Price() > b.Price(); });

                    std::sort(sells.begin(), sells.end(),
                              [](const Order &a, const Order &b)
                              { return a.Price() < b.Price(); });

                    while (!buys.empty() && !sells.empty())
                    {
                        Order &buy = buys.front();
                        Order &sell = sells.front();

                        if (!PriceMatch(buy, sell))
                            break;

                        int qty = std::min(buy.Remaining(), sell.Remaining());
                        double price = sell.Price();

                        trades_.emplace_back(
                            ++tradeSeq_,
                            buy.Id(),
                            sell.Id(),
                            symbol,
                            price,
                            qty,
                            currentTs_);

                        lastPrice_[symbol] = price;

                        buy.Reduce(qty);
                        sell.Reduce(qty);

                        if (buy.Remaining() == 0)
                            buys.erase(buys.begin());
                        if (sell.Remaining() == 0)
                            sells.erase(sells.begin());
                    }
                }

            private:
                mutable std::mutex mu_;

                bool sessionActive_{false};
                std::int64_t currentTs_{0};
                std::int64_t tradeSeq_{0};

                std::unordered_map<std::string, std::vector<Order>> buyBook_;
                std::unordered_map<std::string, std::vector<Order>> sellBook_;

                std::vector<Trade> trades_;
                std::unordered_map<std::string, double> lastPrice_;
            };

            std::shared_ptr<IMarketService> CreateMarketService()
            {
                return std::make_shared<MarketService>();
            }

        }
    }
}
