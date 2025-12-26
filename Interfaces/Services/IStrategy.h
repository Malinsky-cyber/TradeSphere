#pragma once

#include <string>
#include <vector>
#include <optional>
#include <cstdint>
#include <stdexcept>

#include "../../Core/Entities/Order.h"
#include "../../Core/Entities/Trade.h"
#include "../../Core/Entities/Portfolio.h"

namespace TradeSphere
{
    namespace Interfaces
    {
        namespace Strategies
        {

            using TradeSphere::Core::Entities::Order;
            using TradeSphere::Core::Entities::Portfolio;
            using TradeSphere::Core::Entities::Trade;

            // ============================================================
            // StrategyType
            // ============================================================
            enum class StrategyType
            {
                Undefined = 0,
                MarketMaking,
                TrendFollowing,
                Arbitrage,
                MeanReversion,
                Scalping,
                Custom
            };

            // ============================================================
            // StrategySignal
            // ============================================================
            enum class StrategySignal
            {
                None = 0,
                Buy,
                Sell,
                CancelAll,
                ReduceExposure
            };

            // ============================================================
            // StrategyContext
            // ============================================================
            // Контекст, який передається стратегії на кожному тіку
            // або події (нова ціна, новий trade, таймер тощо)
            // ============================================================
            struct StrategyContext final
            {
                std::string symbol;

                // Поточна ціна (якщо доступна)
                std::optional<double> marketPrice;

                // Портфель трейдера
                const Portfolio &portfolio;

                // Активні ордери по символу
                std::vector<Order> activeOrders;

                // Останні трейди (опційно)
                std::vector<Trade> recentTrades;

                // Timestamp події
                std::int64_t timestamp{0};

                void Validate() const
                {
                    if (symbol.empty())
                        throw std::logic_error("StrategyContext: symbol is empty");

                    if (timestamp <= 0)
                        throw std::logic_error("StrategyContext: timestamp <= 0");
                }
            };

            // ============================================================
            // StrategyDecision
            // ============================================================
            struct StrategyDecision final
            {
                StrategySignal signal{StrategySignal::None};

                // Якщо стратегія хоче створити ордер
                std::optional<Order> order;

                // Повідомлення (для логів / дебагу)
                std::string reason;

                static StrategyDecision NoAction()
                {
                    return {StrategySignal::None, std::nullopt, {}};
                }

                static StrategyDecision PlaceOrder(Order o, std::string msg = {})
                {
                    return {StrategySignal::Buy, std::move(o), std::move(msg)};
                }

                static StrategyDecision SellOrder(Order o, std::string msg = {})
                {
                    return {StrategySignal::Sell, std::move(o), std::move(msg)};
                }

                static StrategyDecision CancelAll(std::string msg = {})
                {
                    return {StrategySignal::CancelAll, std::nullopt, std::move(msg)};
                }
            };

            // ============================================================
            // StrategyStats
            // ============================================================
            struct StrategyStats final
            {
                std::size_t ticks{0};
                std::size_t ordersPlaced{0};
                std::size_t ordersCancelled{0};

                std::size_t tradesObserved{0};

                void Reset()
                {
                    ticks = 0;
                    ordersPlaced = 0;
                    ordersCancelled = 0;
                    tradesObserved = 0;
                }
            };

            // ============================================================
            // IStrategy (інтерфейс)
            // ============================================================
            class IStrategy
            {
            public:
                virtual ~IStrategy() = default;

                // --------------------------------------------------------
                // Basic info
                // --------------------------------------------------------
                virtual std::string Name() const = 0;
                virtual StrategyType Type() const = 0;

                // --------------------------------------------------------
                // Lifecycle
                // --------------------------------------------------------
                virtual void OnStart() {}
                virtual void OnStop() {}

                // --------------------------------------------------------
                // Main decision method
                // --------------------------------------------------------
                virtual StrategyDecision OnTick(
                    const StrategyContext &ctx) = 0;

                // --------------------------------------------------------
                // Trade notifications
                // --------------------------------------------------------
                virtual void OnTrade(
                    const Trade &trade,
                    const Portfolio &portfolio)
                {
                    (void)trade;
                    (void)portfolio;
                }

                // --------------------------------------------------------
                // Risk / sanity checks
                // --------------------------------------------------------
                virtual bool CanPlaceOrder(
                    const Order &order,
                    const Portfolio &portfolio) const
                {
                    (void)order;
                    (void)portfolio;
                    return true;
                }

                // --------------------------------------------------------
                // Stats
                // --------------------------------------------------------
                virtual StrategyStats GetStats() const = 0;
                virtual void ResetStats() = 0;
            };

        } // namespace Strategies
    } // namespace Interfaces
} // namespace TradeSphere
