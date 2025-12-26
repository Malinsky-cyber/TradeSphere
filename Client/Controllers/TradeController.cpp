
#include <stdexcept>
#include <iostream>

#include "../../Infrastructure/DI/ServiceContainer.h"
#include "../../Interfaces/Services/ITradeService.h"
#include "../../Infrastructure/Logging/Logger.h"

namespace TradeSphere
{
    namespace Client
    {
        namespace Controllers
        {

            using TradeSphere::Core::Entities::Trade;
            using TradeSphere::Infrastructure::DI::ServiceContainer;
            using TradeSphere::Infrastructure::Logging::Logger;
            using TradeSphere::Interfaces::Services::ExecuteTradeContext;
            using TradeSphere::Interfaces::Services::ExecuteTradeResult;
            using TradeSphere::Interfaces::Services::ITradeService;
            using TradeSphere::Interfaces::Services::TradeQuery;

            // --------------------------------------------------------
            // TradeController
            // --------------------------------------------------------
            class TradeController final
            {
            public:
                explicit TradeController(ServiceContainer &container)
                    : container_(container)
                {
                    container_.Validate();
                }

                // ----------------------------------------------------
                // Execute trade (full context)
                // ----------------------------------------------------
                ExecuteTradeResult Execute(const ExecuteTradeContext &ctx)
                {
                    try
                    {
                        ctx.Validate();
                        auto service = container_.TradeService();
                        return service->ExecuteTrade(ctx);
                    }
                    catch (const std::exception &ex)
                    {
                        Logger::Error("TradeController::Execute failed: " + std::string(ex.what()));
                        return ExecuteTradeResult::Rejected(
                            Interfaces::Services::TradeServiceError::InternalError,
                            ex.what());
                    }
                }

                // ----------------------------------------------------
                // Execute trade (simplified)
                // ----------------------------------------------------
                ExecuteTradeResult ExecuteSimple(
                    const Trade &trade,
                    const Core::Entities::Portfolio &buyer,
                    const Core::Entities::Portfolio &seller,
                    double feeRate)
                {
                    try
                    {
                        auto service = container_.TradeService();
                        return service->ExecuteTrade(trade, buyer, seller, feeRate);
                    }
                    catch (const std::exception &ex)
                    {
                        Logger::Error("TradeController::ExecuteSimple failed: " + std::string(ex.what()));
                        return ExecuteTradeResult::Rejected(
                            Interfaces::Services::TradeServiceError::InternalError,
                            ex.what());
                    }
                }

                // ----------------------------------------------------
                // Queries
                // ----------------------------------------------------
                std::vector<Trade> GetAllTrades() const
                {
                    auto service = container_.TradeService();
                    return service->GetAll();
                }

                std::optional<Trade> GetTradeById(std::int64_t id) const
                {
                    auto service = container_.TradeService();
                    return service->GetById(id);
                }

                std::vector<Trade> GetTradesBySymbol(const std::string &symbol) const
                {
                    auto service = container_.TradeService();
                    return service->GetBySymbol(symbol);
                }

                std::vector<Trade> GetTradesByTrader(int traderId) const
                {
                    auto service = container_.TradeService();
                    return service->GetByTrader(traderId);
                }

                std::vector<Trade> QueryTrades(const TradeQuery &query) const
                {
                    query.Validate();
                    auto service = container_.TradeService();
                    return service->Query(query);
                }

                // ----------------------------------------------------
                // Analytics
                // ----------------------------------------------------
                std::size_t Count() const
                {
                    return container_.TradeService()->Count();
                }

                double TotalTurnover() const
                {
                    return container_.TradeService()->TotalTurnover();
                }

                double TotalTurnoverBySymbol(const std::string &symbol) const
                {
                    return container_.TradeService()->TotalTurnoverBySymbol(symbol);
                }

                std::optional<double> LastTradePrice(const std::string &symbol) const
                {
                    return container_.TradeService()->LastTradePrice(symbol);
                }

                // ----------------------------------------------------
                // Maintenance
                // ----------------------------------------------------
                void Clear()
                {
                    container_.TradeService()->Clear();
                }

                void ResetStats()
                {
                    container_.TradeService()->ResetStats();
                }

            private:
                ServiceContainer &container_;
            };

        } // namespace Controllers
    } // namespace Client
} // namespace TradeSphere
