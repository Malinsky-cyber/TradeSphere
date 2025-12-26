#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <optional>
#include <stdexcept>

#include "../../Core/Entities/Order.h"
#include "../../Core/Entities/Portfolio.h"
#include "../../Interfaces/Services/IRiskService.h"

namespace TradeSphere
{
    namespace Interfaces
    {
        namespace Services
        {
            using TradeSphere::Core::Entities::Order;
            using TradeSphere::Core::Entities::Portfolio;

            // ============================================================
            // Типи помилок OrderService
            // ============================================================

            enum class OrderServiceError
            {
                None = 0,
                InvalidOrder,
                RiskRejected,
                NotFound,
                AlreadyClosed,
                MarketUnavailable,
                InternalError
            };

            // ============================================================
            // Результат виконання операції
            // ============================================================

            struct OrderServiceResult final
            {
                bool ok{true};
                OrderServiceError error{OrderServiceError::None};
                std::string message;

                static OrderServiceResult Ok()
                {
                    return {true, OrderServiceError::None, {}};
                }

                static OrderServiceResult Fail(OrderServiceError err, std::string msg)
                {
                    return {false, err, std::move(msg)};
                }
            };

            // ============================================================
            // Результат створення ордера
            // ============================================================

            struct CreateOrderResult final
            {
                bool accepted{false};
                std::int64_t orderId{0};
                OrderServiceError error{OrderServiceError::None};
                std::string message;
            };

            // ============================================================
            // Контекст створення ордера
            // ============================================================

            struct CreateOrderContext final
            {
                Order order;
                const Portfolio &portfolio;
                std::size_t openOrders{0};

                void Validate() const
                {
                    order.Validate();
                }
            };

            // ============================================================
            // Контекст скасування
            // ============================================================

            struct CancelOrderContext final
            {
                std::int64_t orderId{0};
                std::int64_t timestamp{0};

                void Validate() const
                {
                    if (orderId <= 0)
                        throw std::invalid_argument("CancelOrderContext: orderId <= 0");
                    if (timestamp <= 0)
                        throw std::invalid_argument("CancelOrderContext: timestamp <= 0");
                }
            };

            // ============================================================
            // Статистика ордерів
            // ============================================================

            struct OrderServiceStats final
            {
                std::size_t totalOrders{0};
                std::size_t activeOrders{0};
                std::size_t cancelledOrders{0};
                std::size_t rejectedOrders{0};

                double totalNotional{0.0};
            };

            // ============================================================
            // Запити для аналітики
            // ============================================================

            struct OrderQuery final
            {
                std::optional<int> traderId;
                std::optional<std::string> symbol;
                bool activeOnly{false};
            };

            // ============================================================
            // Інтерфейс OrderService
            // ============================================================

            class IOrderService
            {
            public:
                virtual ~IOrderService() = default;

                // --------------------------------------------------------
                // 1. Створення ордерів
                // --------------------------------------------------------

                virtual CreateOrderResult CreateOrder(
                    const CreateOrderContext &ctx) = 0;

                virtual CreateOrderResult CreateOrder(
                    const Order &order,
                    const Portfolio &portfolio) = 0;

                // --------------------------------------------------------
                // 2. Скасування / закриття
                // --------------------------------------------------------

                virtual OrderServiceResult CancelOrder(
                    const CancelOrderContext &ctx) = 0;

                virtual OrderServiceResult CancelOrder(
                    std::int64_t orderId,
                    std::int64_t timestamp) = 0;

                virtual OrderServiceResult CloseOrder(
                    std::int64_t orderId,
                    std::int64_t timestamp) = 0;

                // --------------------------------------------------------
                // 3. Отримання ордерів
                // --------------------------------------------------------

                virtual std::optional<Order> GetOrderById(
                    std::int64_t orderId) const = 0;

                virtual std::vector<Order> GetOrdersByTrader(
                    int traderId) const = 0;

                virtual std::vector<Order> GetOrdersBySymbol(
                    const std::string &symbol) const = 0;

                virtual std::vector<Order> GetActiveOrders() const = 0;

                virtual std::vector<Order> GetActiveOrdersByTrader(
                    int traderId) const = 0;

                // --------------------------------------------------------
                // 4. Перевірки стану
                // --------------------------------------------------------

                virtual bool Exists(std::int64_t orderId) const = 0;

                virtual bool IsOrderActive(std::int64_t orderId) const = 0;

                virtual bool IsOrderClosed(std::int64_t orderId) const = 0;

                // --------------------------------------------------------
                // 5. Аналітика
                // --------------------------------------------------------

                virtual std::size_t CountOrders() const = 0;

                virtual std::size_t CountActiveOrders() const = 0;

                virtual std::size_t CountOrdersByTrader(
                    int traderId) const = 0;

                virtual double TotalNotional() const = 0;

                virtual double TotalNotionalByTrader(
                    int traderId) const = 0;

                virtual std::vector<Order> QueryOrders(
                    const OrderQuery &query) const = 0;

                // --------------------------------------------------------
                // 6. Статистика
                // --------------------------------------------------------

                virtual OrderServiceStats GetStats() const = 0;

                virtual void ResetStats() = 0;

                // --------------------------------------------------------
                // 7. Інтеграція з ризик-менеджментом
                // --------------------------------------------------------

                virtual RiskCheckResult CheckOrderRisk(
                    const Order &order,
                    const Portfolio &portfolio,
                    std::size_t openOrders) const = 0;

                // --------------------------------------------------------
                // 8. Maintenance / lifecycle
                // --------------------------------------------------------

                virtual void Clear() = 0;

                virtual bool ValidateIntegrity() const = 0;

                virtual void OnSessionStart() {}

                virtual void OnSessionEnd() {}
            };

        } // namespace Services
    } // namespace Interfaces
} // namespace TradeSphere
