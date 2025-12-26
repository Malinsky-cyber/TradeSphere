#pragma once

#include <string>
#include <cstdint>
#include <stdexcept>
#include <ostream>

namespace TradeSphere
{
    namespace Core
    {
        namespace Entities
        {
            class Asset
            {
            public:
                // --------------------------------------------------------
                // Constructors
                // --------------------------------------------------------
                Asset() = default;

                explicit Asset(std::string symbol)
                    : symbol_(std::move(symbol))
                {
                    Validate();
                }

                Asset(std::string symbol,
                      double minPriceStep,
                      int minQuantity,
                      bool tradable = true)
                    : symbol_(std::move(symbol)),
                      minPriceStep_(minPriceStep),
                      minQuantity_(minQuantity),
                      tradable_(tradable)
                {
                    Validate();
                }

                // --------------------------------------------------------
                // Getters
                // --------------------------------------------------------
                const std::string &Symbol() const noexcept
                {
                    return symbol_;
                }

                double MinPriceStep() const noexcept
                {
                    return minPriceStep_;
                }

                int MinQuantity() const noexcept
                {
                    return minQuantity_;
                }

                bool IsTradable() const noexcept
                {
                    return tradable_;
                }

                // --------------------------------------------------------
                // Trading controls
                // --------------------------------------------------------
                void EnableTrading() noexcept
                {
                    tradable_ = true;
                }

                void DisableTrading() noexcept
                {
                    tradable_ = false;
                }

                // --------------------------------------------------------
                // Validation helpers
                // --------------------------------------------------------
                bool IsPriceValid(double price) const
                {
                    if (price <= 0.0)
                        return false;

                    if (minPriceStep_ > 0.0)
                    {
                        double k = price / minPriceStep_;
                        return static_cast<std::int64_t>(k + 1e-9) > 0;
                    }
                    return true;
                }

                bool IsQuantityValid(int qty) const
                {
                    if (qty <= 0)
                        return false;

                    if (minQuantity_ > 0)
                        return qty >= minQuantity_;

                    return true;
                }

                // --------------------------------------------------------
                // Validation
                // --------------------------------------------------------
                void Validate() const
                {
                    if (symbol_.empty())
                        throw std::logic_error("Asset symbol must not be empty");

                    if (minPriceStep_ < 0.0)
                        throw std::logic_error("Asset minPriceStep < 0");

                    if (minQuantity_ < 0)
                        throw std::logic_error("Asset minQuantity < 0");
                }

                // --------------------------------------------------------
                // Debug output
                // --------------------------------------------------------
                friend std::ostream &operator<<(std::ostream &os, const Asset &a)
                {
                    os << "Asset["
                       << "symbol=" << a.symbol_
                       << ", minPriceStep=" << a.minPriceStep_
                       << ", minQty=" << a.minQuantity_
                       << ", tradable=" << (a.tradable_ ? "true" : "false")
                       << "]";
                    return os;
                }

                // --------------------------------------------------------
                // Comparison (by symbol)
                // --------------------------------------------------------
                bool operator==(const Asset &other) const noexcept
                {
                    return symbol_ == other.symbol_;
                }

                bool operator!=(const Asset &other) const noexcept
                {
                    return !(*this == other);
                }

            private:
                // --------------------------------------------------------
                // Fields
                // --------------------------------------------------------
                std::string symbol_;
                double minPriceStep_{0.0};
                int minQuantity_{0};
                bool tradable_{true};
            };

        } // namespace Entities
    } // namespace Core
} // namespace TradeSphere
