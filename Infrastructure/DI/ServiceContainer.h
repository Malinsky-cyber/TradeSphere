#pragma once

#include <memory>
#include <stdexcept>
#include <string>

#include "../../Interfaces/Repositories/IOrderRepository.h"
#include "../../Interfaces/Repositories/ITradeRepository.h"
#include "../../Interfaces/Repositories/ITraderRepository.h"

#include "../../Interfaces/Services/IOrderService.h"
#include "../../Interfaces/Services/IMarketService.h"
#include "../../Interfaces/Services/IRiskService.h"
#include "../../Interfaces/Services/ITradeService.h" // ✅ ДОДАНО

namespace TradeSphere
{
    namespace Infrastructure
    {
        namespace DI
        {

            // --------------------------------------------------------
            // DI container exception
            // --------------------------------------------------------
            class ServiceContainerException : public std::logic_error
            {
            public:
                explicit ServiceContainerException(const std::string &msg)
                    : std::logic_error(msg) {}
            };

            // --------------------------------------------------------
            // ServiceContainer
            // --------------------------------------------------------
            class ServiceContainer final
            {
            public:
                ServiceContainer() = default;
                ~ServiceContainer() = default;

                ServiceContainer(const ServiceContainer &) = delete;
                ServiceContainer &operator=(const ServiceContainer &) = delete;

                // ----------------------------------------------------
                // Repository registration
                // ----------------------------------------------------
                void RegisterOrderRepository(
                    std::shared_ptr<Interfaces::Repositories::IOrderRepository> repo)
                {
                    if (!repo)
                        throw ServiceContainerException("OrderRepository is null");
                    orderRepository_ = std::move(repo);
                }

                void RegisterTradeRepository(
                    std::shared_ptr<Interfaces::Repositories::ITradeRepository> repo)
                {
                    if (!repo)
                        throw ServiceContainerException("TradeRepository is null");
                    tradeRepository_ = std::move(repo);
                }

                void RegisterTraderRepository(
                    std::shared_ptr<Interfaces::Repositories::ITraderRepository> repo)
                {
                    if (!repo)
                        throw ServiceContainerException("TraderRepository is null");
                    traderRepository_ = std::move(repo);
                }

                // ----------------------------------------------------
                // Service registration
                // ----------------------------------------------------
                void RegisterOrderService(
                    std::shared_ptr<Interfaces::Services::IOrderService> service)
                {
                    if (!service)
                        throw ServiceContainerException("OrderService is null");
                    orderService_ = std::move(service);
                }

                void RegisterMarketService(
                    std::shared_ptr<Interfaces::Services::IMarketService> service)
                {
                    if (!service)
                        throw ServiceContainerException("MarketService is null");
                    marketService_ = std::move(service);
                }

                void RegisterRiskService(
                    std::shared_ptr<Interfaces::Services::IRiskService> service)
                {
                    if (!service)
                        throw ServiceContainerException("RiskService is null");
                    riskService_ = std::move(service);
                }

                void RegisterTradeService( // ✅ ДОДАНО
                    std::shared_ptr<Interfaces::Services::ITradeService> service)
                {
                    if (!service)
                        throw ServiceContainerException("TradeService is null");
                    tradeService_ = std::move(service);
                }

                // ----------------------------------------------------
                // Repository accessors
                // ----------------------------------------------------
                std::shared_ptr<Interfaces::Repositories::IOrderRepository>
                OrderRepository() const
                {
                    Ensure_(orderRepository_, "OrderRepository");
                    return orderRepository_;
                }

                std::shared_ptr<Interfaces::Repositories::ITradeRepository>
                TradeRepository() const
                {
                    Ensure_(tradeRepository_, "TradeRepository");
                    return tradeRepository_;
                }

                std::shared_ptr<Interfaces::Repositories::ITraderRepository>
                TraderRepository() const
                {
                    Ensure_(traderRepository_, "TraderRepository");
                    return traderRepository_;
                }

                // ----------------------------------------------------
                // Service accessors
                // ----------------------------------------------------
                std::shared_ptr<Interfaces::Services::IOrderService>
                OrderService() const
                {
                    Ensure_(orderService_, "OrderService");
                    return orderService_;
                }

                std::shared_ptr<Interfaces::Services::IMarketService>
                MarketService() const
                {
                    Ensure_(marketService_, "MarketService");
                    return marketService_;
                }

                std::shared_ptr<Interfaces::Services::IRiskService>
                RiskService() const
                {
                    Ensure_(riskService_, "RiskService");
                    return riskService_;
                }

                std::shared_ptr<Interfaces::Services::ITradeService>
                TradeService() const // ✅ ДОДАНО
                {
                    Ensure_(tradeService_, "TradeService");
                    return tradeService_;
                }

                // ----------------------------------------------------
                // Validation (ДЛЯ ConsoleUI)
                // ----------------------------------------------------
                void Validate() const // ✅ САМЕ ЦЕ ЧЕКАЄ ConsoleUI
                {
                    if (!orderRepository_)
                        throw ServiceContainerException("OrderRepository not registered");
                    if (!tradeRepository_)
                        throw ServiceContainerException("TradeRepository not registered");
                    if (!orderService_)
                        throw ServiceContainerException("OrderService not registered");
                    if (!marketService_)
                        throw ServiceContainerException("MarketService not registered");
                    if (!riskService_)
                        throw ServiceContainerException("RiskService not registered");
                    if (!tradeService_)
                        throw ServiceContainerException("TradeService not registered");
                }

                // ----------------------------------------------------
                // Reset / cleanup
                // ----------------------------------------------------
                void Reset()
                {
                    orderService_.reset();
                    marketService_.reset();
                    riskService_.reset();
                    tradeService_.reset();

                    orderRepository_.reset();
                    tradeRepository_.reset();
                    traderRepository_.reset();
                }

            private:
                template <typename T>
                static void Ensure_(const std::shared_ptr<T> &ptr,
                                    const char *name)
                {
                    if (!ptr)
                        throw ServiceContainerException(
                            std::string(name) + " is not registered");
                }

            private:
                // ----------------------------------------------------
                // Repositories
                // ----------------------------------------------------
                std::shared_ptr<Interfaces::Repositories::IOrderRepository>
                    orderRepository_;

                std::shared_ptr<Interfaces::Repositories::ITradeRepository>
                    tradeRepository_;

                std::shared_ptr<Interfaces::Repositories::ITraderRepository>
                    traderRepository_;

                // ----------------------------------------------------
                // Services
                // ----------------------------------------------------
                std::shared_ptr<Interfaces::Services::IOrderService>
                    orderService_;

                std::shared_ptr<Interfaces::Services::IMarketService>
                    marketService_;

                std::shared_ptr<Interfaces::Services::IRiskService>
                    riskService_;

                std::shared_ptr<Interfaces::Services::ITradeService>
                    tradeService_; // ✅ ДОДАНО
            };

        } // namespace DI
    } // namespace Infrastructure
} // namespace TradeSphere
