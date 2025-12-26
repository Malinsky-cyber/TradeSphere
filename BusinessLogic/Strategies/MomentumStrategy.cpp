#include <algorithm>
#include <numeric>
#include <cmath>
#include <stdexcept>

#include "../../Interfaces/Services/IStrategy.h"
#include "../../Core/Entities/Order.h"
#include "../../Core/Entities/Trade.h"
#include "../../Core/Entities/Portfolio.h"
#include "../../Core/Enums/OrderSide.h"
#include "../../Core/Enums/OrderType.h"

namespace TradeSphere
{
    namespace BusinessLogic
    {
        namespace Strategies
        {

            using TradeSphere::Interfaces::Strategies::IStrategy;
            using TradeSphere::Interfaces::Strategies::StrategyContext;
            using TradeSphere::Interfaces::Strategies::StrategyDecision;
            using TradeSphere::Interfaces::Strategies::StrategyStats;
            using TradeSphere::Interfaces::Strategies::StrategyType;

            using TradeSphere::Core::Entities::Order;
            using TradeSphere::Core::Entities::Portfolio;
            using TradeSphere::Core::Entities::Trade;

            using TradeSphere::Core::Enums::OrderSide;
            using TradeSphere::Core::Enums::OrderType;

            // ========================================================
            // MomentumStrategy
            // ========================================================
            class MomentumStrategy final : public IStrategy
            {
            public:
                MomentumStrategy() = default;
                ~MomentumStrategy() override = default;

                // ----------------------------------------------------
                // Metadata
                // ----------------------------------------------------
                std::string Name() const override
                {
                    return "MomentumStrategy";
                }

                StrategyType Type() const override
                {
                    return StrategyType::TrendFollowing;
                }

                // ----------------------------------------------------
                // Lifecycle
                // ----------------------------------------------------
                void OnStart() override
                {
                    stats_.Reset();
                }

                void OnStop() override
                {
                    // nothing to cleanup
                }

                // ----------------------------------------------------
                // Main decision logic
                // ----------------------------------------------------
                StrategyDecision OnTick(const StrategyContext &ctx) override
                {
                    ++stats_.ticks;

                    ctx.Validate();

                    if (ctx.recentTrades.size() < minTrades_)
                        return StrategyDecision::NoAction();

                    // ------------------------------------------------
                    // Extract recent prices
                    // ------------------------------------------------
                    std::vector<double> prices;
                    prices.reserve(ctx.recentTrades.size());

                    for (const auto &t : ctx.recentTrades)
                        prices.push_back(t.Price());

                    if (prices.size() < 2)
                        return StrategyDecision::NoAction();

                    // ------------------------------------------------
                    // Compute momentum
                    // ------------------------------------------------
                    double momentum = ComputeMomentum_(prices);

                    // ------------------------------------------------
                    // BUY signal
                    // ------------------------------------------------
                    if (momentum > buyThreshold_)
                    {
                        Order buyOrder = BuildOrder_(
                            ctx,
                            OrderSide::Buy,
                            prices.back());

                        if (!CanPlaceOrder(buyOrder, ctx.portfolio))
                            return StrategyDecision::NoAction();

                        ++stats_.ordersPlaced;

                        return StrategyDecision::PlaceOrder(
                            buyOrder,
                            "Momentum BUY signal");
                    }

                    // ------------------------------------------------
                    // SELL signal
                    // ------------------------------------------------
                    if (momentum < -sellThreshold_)
                    {
                        Order sellOrder = BuildOrder_(
                            ctx,
                            OrderSide::Sell,
                            prices.back());

                        if (!CanPlaceOrder(sellOrder, ctx.portfolio))
                            return StrategyDecision::NoAction();

                        ++stats_.ordersPlaced;

                        return StrategyDecision::SellOrder(
                            sellOrder,
                            "Momentum SELL signal");
                    }

                    return StrategyDecision::NoAction();
                }

                // ----------------------------------------------------
                // Trade notification
                // ----------------------------------------------------
                void OnTrade(
                    const Trade &trade,
                    const Portfolio &portfolio) override
                {
                    (void)portfolio;
                    (void)trade;
                    ++stats_.tradesObserved;
                }

                // ----------------------------------------------------
                // Risk checks
                // ----------------------------------------------------
                bool CanPlaceOrder(
                    const Order &order,
                    const Portfolio &portfolio) const override
                {
                    try
                    {
                        order.Validate();
                        portfolio.Validate();
                        return true;
                    }
                    catch (...)
                    {
                        return false;
                    }
                }

                // ----------------------------------------------------
                // Stats
                // ----------------------------------------------------
                StrategyStats GetStats() const override
                {
                    return stats_;
                }

                void ResetStats() override
                {
                    stats_.Reset();
                }

            private:
                // ----------------------------------------------------
                // Helpers
                // ----------------------------------------------------
                static double ComputeMomentum_(
                    const std::vector<double> &prices)
                {
                    if (prices.size() < 2)
                        return 0.0;

                    double first = prices.front();
                    double last = prices.back();

                    if (first <= 0.0)
                        return 0.0;

                    return (last - first) / first;
                }

                Order BuildOrder_(
                    const StrategyContext &ctx,
                    OrderSide side,
                    double marketPrice) const
                {
                    const double price =
                        (side == OrderSide::Buy)
                            ? marketPrice * (1.0 + priceOffset_)
                            : marketPrice * (1.0 - priceOffset_);

                    return Order(
                        ctx.timestamp, // orderId (sim)
                        1,             // traderId (sim)
                        ctx.symbol,
                        side,
                        OrderType::Limit,
                        price,
                        defaultQty_,
                        ctx.timestamp);
                }

            private:
                // ----------------------------------------------------
                // Configuration
                // ----------------------------------------------------
                std::size_t minTrades_{5};
                double buyThreshold_{0.003};  // +0.3%
                double sellThreshold_{0.003}; // -0.3%
                double priceOffset_{0.001};   // 0.1%
                int defaultQty_{1};

                // ----------------------------------------------------
                // Stats
                // ----------------------------------------------------
                StrategyStats stats_;
            };

        } // namespace Strategies
    } // namespace BusinessLogic
} // namespace TradeSphere
