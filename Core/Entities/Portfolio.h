#pragma once

#include <string>
#include <unordered_map>
#include <stdexcept>
#include <ostream>
#include <iomanip>

namespace TradeSphere
{
    namespace Core
    {
        namespace Entities
        {

            class Portfolio
            {
            public:
                // -----------------------------------------------------
                // Конструктори
                // -----------------------------------------------------
                Portfolio() = default;

                explicit Portfolio(int traderId, double initialBalance = 0.0)
                    : traderId_(traderId),
                      balance_(initialBalance)
                {
                    Validate();
                }

                // -----------------------------------------------------
                // Ідентифікація
                // -----------------------------------------------------
                int TraderId() const noexcept
                {
                    return traderId_;
                }

                // -----------------------------------------------------
                // Баланс
                // -----------------------------------------------------
                double Balance() const noexcept
                {
                    return balance_;
                }

                bool HasSufficientBalance(double amount) const noexcept
                {
                    return balance_ >= amount;
                }

                void Deposit(double amount)
                {
                    if (amount <= 0.0)
                        throw std::invalid_argument("Deposit amount must be positive");

                    balance_ += amount;
                }

                void Withdraw(double amount)
                {
                    if (amount <= 0.0)
                        throw std::invalid_argument("Withdraw amount must be positive");

                    if (amount > balance_)
                        throw std::logic_error("Insufficient balance");

                    balance_ -= amount;
                }

                // -----------------------------------------------------
                // Активи
                // -----------------------------------------------------
                bool HasAsset(const std::string &symbol) const
                {
                    return assets_.find(symbol) != assets_.end();
                }

                int AssetQuantity(const std::string &symbol) const
                {
                    auto it = assets_.find(symbol);
                    return (it != assets_.end()) ? it->second : 0;
                }

                bool HasSufficientAsset(const std::string &symbol, int quantity) const
                {
                    if (quantity <= 0)
                        return false;
                    return AssetQuantity(symbol) >= quantity;
                }

                // -----------------------------------------------------
                // Операції з активами
                // -----------------------------------------------------
                void AddAsset(const std::string &symbol, int quantity)
                {
                    if (symbol.empty())
                        throw std::invalid_argument("Asset symbol must not be empty");

                    if (quantity <= 0)
                        throw std::invalid_argument("Asset quantity must be positive");

                    assets_[symbol] += quantity;
                }

                void RemoveAsset(const std::string &symbol, int quantity)
                {
                    if (symbol.empty())
                        throw std::invalid_argument("Asset symbol must not be empty");

                    if (quantity <= 0)
                        throw std::invalid_argument("Asset quantity must be positive");

                    auto it = assets_.find(symbol);
                    if (it == assets_.end() || it->second < quantity)
                        throw std::logic_error("Insufficient asset quantity");

                    it->second -= quantity;

                    if (it->second == 0)
                        assets_.erase(it);
                }

                // -----------------------------------------------------
                // Buy / Sell операції (базова симуляція)
                // -----------------------------------------------------
                void ExecuteBuy(const std::string &symbol,
                                int quantity,
                                double price)
                {
                    if (symbol.empty())
                        throw std::invalid_argument("Symbol must not be empty");

                    if (quantity <= 0)
                        throw std::invalid_argument("Quantity must be positive");

                    if (price <= 0.0)
                        throw std::invalid_argument("Price must be positive");

                    double cost = price * static_cast<double>(quantity);

                    if (!HasSufficientBalance(cost))
                        throw std::logic_error("Insufficient balance for buy");

                    balance_ -= cost;
                    assets_[symbol] += quantity;
                }

                void ExecuteSell(const std::string &symbol,
                                 int quantity,
                                 double price)
                {
                    if (symbol.empty())
                        throw std::invalid_argument("Symbol must not be empty");

                    if (quantity <= 0)
                        throw std::invalid_argument("Quantity must be positive");

                    if (price <= 0.0)
                        throw std::invalid_argument("Price must be positive");

                    if (!HasSufficientAsset(symbol, quantity))
                        throw std::logic_error("Insufficient asset for sell");

                    double proceeds = price * static_cast<double>(quantity);

                    RemoveAsset(symbol, quantity);
                    balance_ += proceeds;
                }

                // -----------------------------------------------------
                // Агреговані розрахунки
                // -----------------------------------------------------
                double TotalAssetValue(
                    const std::unordered_map<std::string, double> &marketPrices) const
                {
                    double total = 0.0;

                    for (const auto &[symbol, qty] : assets_)
                    {
                        auto it = marketPrices.find(symbol);
                        if (it != marketPrices.end())
                        {
                            total += it->second * static_cast<double>(qty);
                        }
                    }
                    return total;
                }

                double TotalEquity(
                    const std::unordered_map<std::string, double> &marketPrices) const
                {
                    return balance_ + TotalAssetValue(marketPrices);
                }

                // -----------------------------------------------------
                // Очистка
                // -----------------------------------------------------
                void ClearAssets() noexcept
                {
                    assets_.clear();
                }

                // -----------------------------------------------------
                // Валідація
                // -----------------------------------------------------
                void Validate() const
                {
                    if (traderId_ <= 0)
                        throw std::logic_error("TraderId must be positive");

                    if (balance_ < 0.0)
                        throw std::logic_error("Balance cannot be negative");
                }

                // -----------------------------------------------------
                // Вивід у потік
                // -----------------------------------------------------
                friend std::ostream &operator<<(std::ostream &os, const Portfolio &p)
                {
                    os << "Portfolio[trader=" << p.traderId_
                       << ", balance=" << std::fixed << std::setprecision(2)
                       << p.balance_ << ", assets={";

                    bool first = true;
                    for (const auto &[symbol, qty] : p.assets_)
                    {
                        if (!first)
                            os << ", ";
                        os << symbol << ":" << qty;
                        first = false;
                    }
                    os << "}]";
                    return os;
                }

                // -----------------------------------------------------
                // Порівняння (по трейдеру)
                // -----------------------------------------------------
                bool operator==(const Portfolio &other) const noexcept
                {
                    return traderId_ == other.traderId_;
                }

                bool operator!=(const Portfolio &other) const noexcept
                {
                    return !(*this == other);
                }

            private:
                // -----------------------------------------------------
                // Поля
                // -----------------------------------------------------
                int traderId_{0};
                double balance_{0.0};

                // symbol -> quantity
                std::unordered_map<std::string, int> assets_;
            };

        } // namespace Entities
    } // namespace Core
} // namespace TradeSphere
