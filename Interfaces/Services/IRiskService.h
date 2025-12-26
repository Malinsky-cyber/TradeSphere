#pragma once

#include <string>
#include <vector>
#include <optional>
#include <cstdint>
#include <stdexcept>
#include <unordered_map>

#include "../../Core/Entities/Order.h"
#include "../../Core/Entities/Trade.h"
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
            // Типи ризиків
            // ============================================================
            enum class RiskType
            {
                None = 0,
                Balance,
                Asset,
                Price,
                Quantity,
                Exposure,
                Leverage,
                Market,
                Compliance,
                Internal
            };

            // ============================================================
            // Результат перевірки ризику
            // ============================================================
            struct RiskCheckResult final
            {
                bool allowed{true};
                RiskType type{RiskType::None};
                std::string message;

                static RiskCheckResult Allow()
                {
                    return {true, RiskType::None, {}};
                }

                static RiskCheckResult Reject(RiskType t, std::string msg)
                {
                    return {false, t, std::move(msg)};
                }
            };

            // ============================================================
            // Ліміти трейдера
            // ============================================================
            struct TraderLimits final
            {
                double maxOrderNotional{0.0}; // 0 = unlimited
                int maxOrderQuantity{0};      // 0 = unlimited
                double maxExposure{0.0};      // 0 = unlimited
                int maxOpenOrders{0};         // 0 = unlimited

                bool HasOrderLimits() const noexcept
                {
                    return maxOrderNotional > 0.0 || maxOrderQuantity > 0;
                }
            };

            // ============================================================
            // Контекст перевірки ордера
            // ============================================================
            struct OrderRiskContext final
            {
                const Order &order;
                const Portfolio &portfolio;
                std::size_t currentOpenOrders{0};

                double marketPrice{0.0}; // опційно

                void Validate() const
                {
                    if (currentOpenOrders > 1'000'000)
                        throw std::logic_error("Too many open orders");
                }
            };

            // ============================================================
            // Контекст перевірки угоди
            // ============================================================
            struct TradeRiskContext final
            {
                const Trade &trade;
                const Portfolio &buyerPortfolio;
                const Portfolio &sellerPortfolio;

                double feeRate{0.0};

                void Validate() const
                {
                    if (feeRate < 0.0)
                        throw std::logic_error("Fee rate cannot be negative");
                }
            };

            // ============================================================
            // Статистика ризиків (для логування / аналітики)
            // ============================================================
            struct RiskStats final
            {
                std::size_t totalChecks{0};
                std::size_t rejectedChecks{0};

                std::size_t balanceRejections{0};
                std::size_t assetRejections{0};
                std::size_t limitRejections{0};
                std::size_t priceRejections{0};
            };

            // ============================================================
            // Інтерфейс RiskService
            // ============================================================
            class IRiskService
            {
            public:
                virtual ~IRiskService() = default;

                // --------------------------------------------------------
                // 1. Перевірка ордера
                // --------------------------------------------------------

                // Основна перевірка можливості розміщення ордера
                virtual RiskCheckResult CheckOrder(
                    const OrderRiskContext &ctx) const = 0;

                // Швидка перевірка (без контексту ринку)
                virtual bool CanPlaceOrder(
                    const Order &order,
                    const Portfolio &portfolio) const = 0;

                // --------------------------------------------------------
                // 2. Перевірка угоди
                // --------------------------------------------------------

                // Перед виконанням trade
                virtual RiskCheckResult CheckTrade(
                    const TradeRiskContext &ctx) const = 0;

                // --------------------------------------------------------
                // 3. Ліміти
                // --------------------------------------------------------

                // Отримати ліміти трейдера
                virtual TraderLimits GetLimitsForTrader(int traderId) const = 0;

                // Встановити/оновити ліміти трейдера
                virtual void SetLimitsForTrader(
                    int traderId,
                    const TraderLimits &limits) = 0;

                // --------------------------------------------------------
                // 4. Exposure / leverage
                // --------------------------------------------------------

                // Поточна експозиція трейдера
                virtual double CalculateExposure(
                    const Portfolio &portfolio,
                    const std::unordered_map<std::string, double> &marketPrices) const = 0;

                // Перевірка експозиції
                virtual bool CheckExposureLimit(
                    const Portfolio &portfolio,
                    const TraderLimits &limits,
                    const std::unordered_map<std::string, double> &marketPrices) const = 0;

                // --------------------------------------------------------
                // 5. Market sanity checks
                // --------------------------------------------------------

                // Перевірка адекватності ціни (anti-fat-finger)
                virtual bool IsPriceReasonable(
                    const Order &order,
                    double marketPrice,
                    double maxDeviationPercent) const = 0;

                // --------------------------------------------------------
                // 6. Статистика
                // --------------------------------------------------------

                virtual RiskStats GetStats() const = 0;

                virtual void ResetStats() = 0;

                // --------------------------------------------------------
                // 7. Maintenance / hooks
                // --------------------------------------------------------

                // Викликається при старті симуляції
                virtual void OnSessionStart() {}

                // Викликається при завершенні
                virtual void OnSessionEnd() {}

                // Очистити всі внутрішні дані (для тестів)
                virtual void Clear() {}
            };

        } // namespace Services
    } // namespace Interfaces
} // namespace TradeSphere
