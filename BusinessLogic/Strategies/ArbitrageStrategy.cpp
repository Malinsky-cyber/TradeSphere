
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <sstream>
#include <memory>

#include "../../Interfaces/Services/IStrategy.h"
#include "../../Utils/MathUtils.h"
#include "../../Utils/TimeUtils.h"

namespace TradeSphere
{
    namespace BusinessLogic
    {
        namespace Strategies
        {

            using TradeSphere::Interfaces::Strategies::IStrategy;
            using TradeSphere::Interfaces::Strategies::StrategyContext;
            using TradeSphere::Interfaces::Strategies::StrategyDecision;
            using TradeSphere::Interfaces::Strategies::StrategySignal;
            using TradeSphere::Interfaces::Strategies::StrategyStats;
            using TradeSphere::Interfaces::Strategies::StrategyType;

            using TradeSphere::Core::Entities::Order;
            using TradeSphere::Core::Entities::Portfolio;
            using TradeSphere::Core::Entities::Trade;

            using TradeSphere::Utils::AlmostEqual;
            using TradeSphere::Utils::IsPositive;
            using TradeSphere::Utils::Notional;
            using TradeSphere::Utils::NowUnixSeconds;

            // ============================================================
            // ArbitrageStrategy
            // ============================================================
            class ArbitrageStrategy final : public IStrategy
            {
            public:
                ArbitrageStrategy(int traderId,
                                  double deviationThresholdPercent,
                                  int baseOrderQty)
                    : traderId_(traderId),
                      deviationThreshold_(deviationThresholdPercent),
                      baseQty_(baseOrderQty)
                {
                    if (traderId_ <= 0)
                        throw std::logic_error("ArbitrageStrategy: traderId <= 0");

                    if (deviationThreshold_ <= 0.0)
                        throw std::logic_error("ArbitrageStrategy: deviationThreshold <= 0");

                    if (baseQty_ <= 0)
                        throw std::logic_error("ArbitrageStrategy: baseQty <= 0");
                }

                // --------------------------------------------------------
                // Basic info
                // --------------------------------------------------------
                std::string Name() const override
                {
                    return "SimpleArbitrageStrategy";
                }

                StrategyType Type() const override
                {
                    return StrategyType::Arbitrage;
                }

                // --------------------------------------------------------
                // Lifecycle
                // --------------------------------------------------------
                void OnStart() override
                {
                    stats_.Reset();
                }

                void OnStop() override
                {
                    // no-op
                }

                // --------------------------------------------------------
                // Main decision logic
                // --------------------------------------------------------
                StrategyDecision OnTick(const StrategyContext &ctx) override
                {
                    stats_.ticks++;

                    ctx.Validate();

                    if (!ctx.marketPrice.has_value())
                        return StrategyDecision::NoAction();

                    const double marketPrice = *ctx.marketPrice;

                    if (!IsPositive(marketPrice))
                        return StrategyDecision::NoAction();

                    // ----------------------------------------------------
                    // Determine fair price from recent trades
                    // ----------------------------------------------------
                    const double fairPrice = ComputeFairPrice_(ctx.recentTrades);

                    if (!IsPositive(fairPrice))
                        return StrategyDecision::NoAction();

                    const double deviationPercent =
                        (marketPrice - fairPrice) / fairPrice * 100.0;

                    // ----------------------------------------------------
                    // BUY if market << fair
                    // ----------------------------------------------------
                    if (deviationPercent <= -deviationThreshold_)
                    {
                        Order buyOrder = BuildOrder_(
                            ctx.symbol,
                            true,
                            marketPrice,
                            ctx.timestamp);

                        stats_.ordersPlaced++;
                        return StrategyDecision::PlaceOrder(
                            buyOrder,
                            BuildReason_("BUY", marketPrice, fairPrice));
                    }

                    // ----------------------------------------------------
                    // SELL if market >> fair
                    // ----------------------------------------------------
                    if (deviationPercent >= deviationThreshold_)
                    {
                        Order sellOrder = BuildOrder_(
                            ctx.symbol,
                            false,
                            marketPrice,
                            ctx.timestamp);

                        stats_.ordersPlaced++;
                        return StrategyDecision::SellOrder(
                            sellOrder,
                            BuildReason_("SELL", marketPrice, fairPrice));
                    }

                    return StrategyDecision::NoAction();
                }

                // --------------------------------------------------------
                // Trade notification
                // --------------------------------------------------------
                void OnTrade(const Trade &trade,
                             const Portfolio & /*portfolio*/) override
                {
                    stats_.tradesObserved++;

                    lastTradePrice_ = trade.Price();
                    lastTradeTs_ = trade.Timestamp();
                }

                // --------------------------------------------------------
                // Risk check (simple)
                // --------------------------------------------------------
                bool CanPlaceOrder(const Order &order,
                                   const Portfolio &portfolio) const override
                {
                    try
                    {
                        order.Validate();
                        portfolio.Validate();

                        const double orderValue =
                            Notional(order.Price(), order.Quantity());

                        return order.Quantity() > 0 && order.Price() > 0.0;
                    }
                    catch (...)
                    {
                        return false;
                    }
                }

                // --------------------------------------------------------
                // Stats
                // --------------------------------------------------------
                StrategyStats GetStats() const override
                {
                    return stats_;
                }

                void ResetStats() override
                {
                    stats_.Reset();
                }

            private:
                // --------------------------------------------------------
                // Helpers
                // --------------------------------------------------------
                double ComputeFairPrice_(const std::vector<Trade> &trades) const
                {
                    if (trades.empty())
                        return lastTradePrice_;

                    double sum = 0.0;
                    int count = 0;

                    for (const auto &t : trades)
                    {
                        if (t.Price() > 0.0)
                        {
                            sum += t.Price();
                            ++count;
                        }
                    }

                    if (count == 0)
                        return lastTradePrice_;

                    return sum / static_cast<double>(count);
                }

                Order BuildOrder_(const std::string &symbol,
                                  bool isBuy,
                                  double price,
                                  std::int64_t ts) const
                {
                    return Order(
                        NextOrderId_(),
                        traderId_,
                        symbol,
                        isBuy
                            ? TradeSphere::Core::Enums::OrderSide::Buy
                            : TradeSphere::Core::Enums::OrderSide::Sell,
                        TradeSphere::Core::Enums::OrderType::Limit,
                        price,
                        baseQty_,
                        ts);
                }

                std::string BuildReason_(const char *side,
                                         double market,
                                         double fair) const
                {
                    std::ostringstream oss;
                    oss << "Arbitrage " << side
                        << " | market=" << market
                        << " fair=" << fair;
                    return oss.str();
                }

                std::int64_t NextOrderId_() const
                {
                    return ++orderSeq_;
                }

            private:
                // --------------------------------------------------------
                // Fields
                // --------------------------------------------------------
                int traderId_{0};
                double deviationThreshold_{0.0};
                int baseQty_{0};

                mutable std::int64_t orderSeq_{0};

                double lastTradePrice_{0.0};
                std::int64_t lastTradeTs_{0};

                StrategyStats stats_;
            };

            // ------------------------------------------------------------
            // Factory helper (optional)
            // ------------------------------------------------------------
            std::shared_ptr<IStrategy>
            CreateArbitrageStrategy(int traderId,
                                    double deviationThresholdPercent,
                                    int baseOrderQty)
            {
                return std::make_shared<ArbitrageStrategy>(
                    traderId,
                    deviationThresholdPercent,
                    baseOrderQty);
            }

        } // namespace Strategies
    } // namespace BusinessLogic
} // namespace TradeSphere
