#include <memory>
#include <mutex>
#include <vector>
#include <optional>
#include <stdexcept>

#include "../../Interfaces/Services/IOrderService.h"
#include "../../Interfaces/Repositories/IOrderRepository.h"
#include "../../Interfaces/Services/IMarketService.h"
#include "../../Interfaces/Services/IRiskService.h"

namespace TradeSphere
{
    namespace BusinessLogic
    {
        namespace Services
        {
            using TradeSphere::Core::Entities::Order;
            using TradeSphere::Core::Entities::Portfolio;
            using TradeSphere::Interfaces::Repositories::IOrderRepository;
            using TradeSphere::Interfaces::Services::CreateOrderResult;
            using TradeSphere::Interfaces::Services::IMarketService;
            using TradeSphere::Interfaces::Services::IOrderService;
            using TradeSphere::Interfaces::Services::IRiskService;
            using TradeSphere::Interfaces::Services::OrderServiceError;
            using TradeSphere::Interfaces::Services::OrderServiceResult;
            using TradeSphere::Interfaces::Services::OrderServiceStats;

            class OrderService final : public IOrderService
            {
            public:
                OrderService(std::shared_ptr<IOrderRepository> repo,
                             std::shared_ptr<IMarketService> market,
                             std::shared_ptr<IRiskService> risk)
                    : repo_(repo), market_(market), risk_(risk)
                {
                    if (!repo_ || !market_ || !risk_)
                        throw std::invalid_argument("OrderService: null dependency");
                }

                // -------- Create --------
                CreateOrderResult CreateOrder(const Order &order,
                                              const Portfolio &portfolio) override
                {
                    std::lock_guard<std::mutex> lock(mu_);

                    try
                    {
                        repo_->Add(order);
                        stats_.totalOrders++;
                        stats_.activeOrders++;

                        return {true, order.Id(), OrderServiceError::None, {}};
                    }
                    catch (const std::exception &ex)
                    {
                        stats_.rejectedOrders++;
                        return {false, 0, OrderServiceError::InternalError, ex.what()};
                    }
                }

                OrderServiceResult CancelOrder(std::int64_t orderId,
                                               std::int64_t timestamp) override
                {
                    std::lock_guard<std::mutex> lock(mu_);

                    if (orderId <= 0 || timestamp <= 0)
                    {
                        return OrderServiceResult::Fail(
                            OrderServiceError::InvalidOrder,
                            "Invalid arguments");
                    }

                    auto o = repo_->GetById(orderId);
                    if (!o.has_value())
                    {
                        return OrderServiceResult::Fail(
                            OrderServiceError::NotFound,
                            "Order not found");
                    }

                    repo_->Remove(orderId);
                    stats_.cancelledOrders++;

                    return OrderServiceResult::Ok();
                }

                // -------- Getters --------
                std::optional<Order> GetOrderById(std::int64_t orderId) const override
                {
                    return repo_->GetById(orderId);
                }

                std::vector<Order> GetOrdersByTrader(int traderId) const override
                {
                    return repo_->GetByTrader(traderId);
                }

                std::vector<Order> GetOrdersBySymbol(const std::string &symbol) const override
                {
                    return repo_->GetBySymbol(symbol);
                }

                std::vector<Order> GetActiveOrders() const override
                {
                    return repo_->GetAll();
                }

                std::vector<Order> GetActiveOrdersByTrader(int traderId) const override
                {
                    return repo_->GetByTrader(traderId);
                }

                // -------- State --------
                bool Exists(std::int64_t orderId) const override
                {
                    return repo_->Exists(orderId);
                }

                bool IsOrderActive(std::int64_t orderId) const override
                {
                    return repo_->Exists(orderId);
                }

                bool IsOrderClosed(std::int64_t orderId) const override
                {
                    return !repo_->Exists(orderId);
                }

                // -------- Analytics --------
                std::size_t CountOrders() const override
                {
                    return repo_->Count();
                }

                std::size_t CountActiveOrders() const override
                {
                    return repo_->Count();
                }

                std::size_t CountOrdersByTrader(int traderId) const override
                {
                    return repo_->GetByTrader(traderId).size();
                }

                double TotalNotional() const override { return 0.0; }
                double TotalNotionalByTrader(int) const override { return 0.0; }

                std::vector<Order> QueryOrders(
                    const TradeSphere::Interfaces::Services::OrderQuery &) const override
                {
                    return repo_->GetAll();
                }

                // -------- Stats --------
                OrderServiceStats GetStats() const override { return stats_; }
                void ResetStats() override { stats_ = {}; }

                // -------- Maintenance --------
                void Clear() override
                {
                    repo_->Clear();
                    stats_ = {};
                }

                bool ValidateIntegrity() const override
                {
                    return true;
                }

            private:
                std::shared_ptr<IOrderRepository> repo_;
                std::shared_ptr<IMarketService> market_;
                std::shared_ptr<IRiskService> risk_;

                mutable std::mutex mu_;
                OrderServiceStats stats_{};
            };

        }
    }
}
