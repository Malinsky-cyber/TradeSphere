#pragma once

#include <string>
#include <cstdint>
#include <stdexcept>

namespace TradeSphere
{
    namespace Infrastructure
    {
        namespace Config
        {

            // ============================================================
            // Environment
            // ============================================================
            enum class Environment
            {
                Development = 0,
                Testing,
                Production
            };

            // ============================================================
            // Market configuration
            // ============================================================
            struct MarketConfig final
            {
                bool enableMatching{true};
                bool allowMarketOrders{true};
                bool allowLimitOrders{true};

                double minPrice{0.0001};
                double maxPrice{1'000'000.0};

                int minQuantity{1};
                int maxQuantity{1'000'000};

                void Validate() const
                {
                    if (minPrice <= 0.0)
                        throw std::logic_error("MarketConfig: minPrice <= 0");

                    if (maxPrice <= minPrice)
                        throw std::logic_error("MarketConfig: maxPrice <= minPrice");

                    if (minQuantity <= 0)
                        throw std::logic_error("MarketConfig: minQuantity <= 0");

                    if (maxQuantity < minQuantity)
                        throw std::logic_error("MarketConfig: maxQuantity < minQuantity");
                }
            };

            // ============================================================
            // Risk configuration
            // ============================================================
            struct RiskConfig final
            {
                bool enabled{true};

                double maxOrderNotional{0.0};   // 0 = unlimited
                double maxExposure{0.0};        // 0 = unlimited
                double maxPriceDeviation{50.0}; // %

                bool enableAntiFatFinger{true};

                void Validate() const
                {
                    if (maxOrderNotional < 0.0)
                        throw std::logic_error("RiskConfig: maxOrderNotional < 0");

                    if (maxExposure < 0.0)
                        throw std::logic_error("RiskConfig: maxExposure < 0");

                    if (maxPriceDeviation < 0.0)
                        throw std::logic_error("RiskConfig: maxPriceDeviation < 0");
                }
            };

            // ============================================================
            // Trade configuration
            // ============================================================
            struct TradeConfig final
            {
                double defaultFeeRate{0.001}; // 0.1%
                bool allowSelfTrading{false};

                void Validate() const
                {
                    if (defaultFeeRate < 0.0)
                        throw std::logic_error("TradeConfig: feeRate < 0");
                }
            };

            // ============================================================
            // System configuration (threads, limits, etc.)
            // ============================================================
            struct SystemConfig final
            {
                std::size_t maxOpenOrders{1'000'000};
                std::size_t maxTradesStored{10'000'000};

                bool enableStatistics{true};

                void Validate() const
                {
                    if (maxOpenOrders == 0)
                        throw std::logic_error("SystemConfig: maxOpenOrders == 0");

                    if (maxTradesStored == 0)
                        throw std::logic_error("SystemConfig: maxTradesStored == 0");
                }
            };

            // ============================================================
            // AppConfig (root)
            // ============================================================
            struct AppConfig final
            {
                Environment environment{Environment::Development};

                MarketConfig market;
                RiskConfig risk;
                TradeConfig trade;
                SystemConfig system;

                std::string appName{"TradeSphere"};
                std::string version{"1.0.0"};

                void Validate() const
                {
                    market.Validate();
                    risk.Validate();
                    trade.Validate();
                    system.Validate();
                }

                bool IsProduction() const noexcept
                {
                    return environment == Environment::Production;
                }

                bool IsTesting() const noexcept
                {
                    return environment == Environment::Testing;
                }
            };

        } // namespace Config
    } // namespace Infrastructure
} // namespace TradeSphere
