

#include <cmath>
#include <string>
#include <memory>

#include "../../Interfaces/Services/IStrategy.h"
#include "../../Core/Enums/OrderSide.h"
#include "../../Core/Enums/OrderType.h"
#include "../../Core/Entities/Trade.h"
#include "../../Core/Entities/Portfolio.h"
#include "../../Core/Entities/Order.h"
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

            // ============================================================
            // MarketMakerStrategy
            // ============================================================
            class MarketMakerStrategy final : public IStrategy
            {
            public:
                MarketMakerStrategy() = default;
                ~MarketMakerStrategy() override = default;

                // --------------------------------------------------------
                // Basic info
                // --------------------------------------------------------
                std::string Name() const override
                {
                    return "MarketMakerStrategy";
                }

                StrategyType Type() const override
                {
                    return StrategyType::MarketMaking;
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
                    // nothing special
                }

                // --------------------------------------------------------
                // Main logic
                // --------------------------------------------------------
                StrategyDecision OnTick(const StrategyContext &ctx) override
                {
                    ctx.Validate();
                    ++stats_.ticks;

                    // If no market price — do nothing
                    if (!ctx.marketPrice.has_value())
                    {
                        return StrategyDecision::NoAction();
                    }

                    const double marketPrice = *ctx.marketPrice;

                    // Very simple spread model
                    const double spreadPercent = 0.002; // 0.2%
                    const double halfSpread = marketPrice * spreadPercent;

                    const double buyPrice = marketPrice - halfSpread;
                    const double sellPrice = marketPrice + halfSpread;

                    const int quantity = 1;

                    // Alternate BUY / SELL to avoid spamming
                    if (placeBuyNext_)
                    {
                        Order buyOrder(
                            NextOrderId_(),
                            traderId_,
                            ctx.symbol,
                            OrderSide::Buy,
                            OrderType::Limit,
                            buyPrice,
                            quantity,
                            ctx.timestamp);

                        if (!CanPlaceOrder(buyOrder, ctx.portfolio))
                        {
                            return StrategyDecision::NoAction();
                        }

                        ++stats_.ordersPlaced;
                        placeBuyNext_ = false;

                        return StrategyDecision::PlaceOrder(
                            buyOrder,
                            "MarketMaker BUY below market");
                    }
                    else
                    {
                        Order sellOrder(
                            NextOrderId_(),
                            traderId_,
                            ctx.symbol,
                            OrderSide::Sell,
                            OrderType::Limit,
                            sellPrice,
                            quantity,
                            ctx.timestamp);

                        if (!CanPlaceOrder(sellOrder, ctx.portfolio))
                        {
                            return StrategyDecision::NoAction();
                        }

                        ++stats_.ordersPlaced;
                        placeBuyNext_ = true;

                        return StrategyDecision::SellOrder(
                            sellOrder,
                            "MarketMaker SELL above market");
                    }
                }

                // --------------------------------------------------------
                // Trade notifications
                // --------------------------------------------------------
                void OnTrade(
                    const Trade &trade,
                    const Portfolio &portfolio) override
                {
                    (void)trade;
                    (void)portfolio;
                    ++stats_.tradesObserved;
                }

                // --------------------------------------------------------
                // Risk checks
                // --------------------------------------------------------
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
                std::int64_t NextOrderId_()
                {
                    return ++orderSeq_;
                }

            private:
                // --------------------------------------------------------
                // State
                // --------------------------------------------------------
                StrategyStats stats_{};

                bool placeBuyNext_{true};
                std::int64_t orderSeq_{0};

                // For simulation (static trader)
                int traderId_{1};
            };

            // ------------------------------------------------------------
            // Factory (optional)
            // ------------------------------------------------------------
            std::unique_ptr<IStrategy> CreateMarketMakerStrategy()
            {
                return std::make_unique<MarketMakerStrategy>();
            }

        } // namespace Strategies
    } // namespace BusinessLogic
} // namespace TradeSphere
