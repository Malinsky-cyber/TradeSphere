#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <optional>
#include <stdexcept>
#include <utility>

#include "../../Core/Entities/Trade.h"
#include "../../Core/Entities/Order.h"
#include "../../Core/Entities/Portfolio.h"

namespace TradeSphere
{
    namespace Interfaces
    {
        namespace Services
        {
            using TradeSphere::Core::Entities::Order;
            using TradeSphere::Core::Entities::Portfolio;
            using TradeSphere::Core::Entities::Trade;
            // ============================================================
            // TradeServiceError
            // ============================================================
            enum class TradeServiceError
            {
                None = 0,
                InvalidArgs,
                NotFound,
                AlreadyProcessed,
                RiskRejected,
                RepositoryError,
                InternalError
            };

            // ============================================================
            // TradeServiceResult (Ok / Fail)
            // ============================================================
            struct TradeServiceResult final
            {
                bool ok{true};
                TradeServiceError error{TradeServiceError::None};
                std::string message;

                static TradeServiceResult Ok(std::string msg = {})
                {
                    return {true, TradeServiceError::None, std::move(msg)};
                }

                static TradeServiceResult Fail(TradeServiceError e, std::string msg)
                {
                    return {false, e, std::move(msg)};
                }
            };

            // ============================================================
            // ExecuteTradeResult
            // ============================================================
            struct ExecuteTradeResult final
            {
                bool executed{false};
                std::int64_t tradeId{0};
                TradeServiceError error{TradeServiceError::None};
                std::string message;

                static ExecuteTradeResult Executed(std::int64_t id, std::string msg = {})
                {
                    return {true, id, TradeServiceError::None, std::move(msg)};
                }

                static ExecuteTradeResult Rejected(TradeServiceError e, std::string msg)
                {
                    return {false, 0, e, std::move(msg)};
                }
            };

            // ============================================================
            // TradeQuery
            // ============================================================
            struct TradeQuery final
            {
                std::optional<std::string> symbol;
                std::optional<int> traderId;
                std::optional<std::int64_t> fromTs;
                std::optional<std::int64_t> toTs;

                bool newestFirst{true};
                std::size_t limit{0};

                void Validate() const
                {
                    if (limit > 5'000'000)
                        throw std::logic_error("TradeQuery: too large limit");

                    if (fromTs && toTs && *fromTs > *toTs)
                        throw std::logic_error("TradeQuery: fromTs > toTs");
                }
            };

            // ============================================================
            // ExecuteTradeContext
            // ============================================================
            struct ExecuteTradeContext final
            {
                Trade trade;
                Portfolio buyerPortfolio;
                Portfolio sellerPortfolio;

                std::optional<Order> buyOrder;
                std::optional<Order> sellOrder;

                double feeRate{0.0};

                void Validate() const
                {
                    if (feeRate < 0.0)
                        throw std::logic_error("feeRate < 0");

                    trade.Validate();
                    buyerPortfolio.Validate();
                    sellerPortfolio.Validate();

                    if (buyOrder)
                        buyOrder->Validate();
                    if (sellOrder)
                        sellOrder->Validate();
                }
            };

            // ============================================================
            // TradeServiceStats
            // ============================================================
            struct TradeServiceStats final
            {
                std::size_t totalTrades{0};
                std::size_t executedTrades{0};
                std::size_t rejectedTrades{0};

                std::size_t riskRejected{0};
                std::size_t internalErrors{0};

                double totalTurnover{0.0};
            };

            // ============================================================
            // ITradeService (ІНТЕРФЕЙС)
            // ============================================================
            class ITradeService
            {
            public:
                virtual ~ITradeService() = default;

                // 1) Execute trade
                virtual ExecuteTradeResult ExecuteTrade(const ExecuteTradeContext &ctx) = 0;

                virtual ExecuteTradeResult ExecuteTrade(
                    const Trade &trade,
                    const Portfolio &buyerPortfolio,
                    const Portfolio &sellerPortfolio,
                    double feeRate) = 0;

                // 2) Queries
                virtual std::optional<Trade> GetById(std::int64_t tradeId) const = 0;
                virtual std::vector<Trade> GetAll() const = 0;
                virtual std::vector<Trade> GetBySymbol(const std::string &symbol) const = 0;
                virtual std::vector<Trade> GetByTrader(int traderId) const = 0;
                virtual std::vector<Trade> Query(const TradeQuery &q) const = 0;

                // 3) Analytics
                virtual std::size_t Count() const = 0;
                virtual double TotalTurnover() const = 0;
                virtual double TotalTurnoverBySymbol(const std::string &symbol) const = 0;
                virtual std::optional<double> VwapBySymbol(const std::string &symbol) const = 0;
                virtual std::optional<double> LastTradePrice(const std::string &symbol) const = 0;

                // 4) Maintenance
                virtual void Clear() = 0;

                // 5) Stats
                virtual TradeServiceStats GetStats() const = 0;
                virtual void ResetStats() = 0;

                // 6) Lifecycle
                virtual void OnSessionStart() {}
                virtual void OnSessionEnd() {}
            };

        } // namespace Services
    } // namespace Interfaces
} // namespace TradeSphere
