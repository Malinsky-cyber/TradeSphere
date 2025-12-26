#pragma once

#include <string>
#include <unordered_map>
#include <cstdint>
#include <stdexcept>
#include <ostream>

namespace TradeSphere
{
    namespace Core
    {
        namespace Entities
        {

            // ============================================================
            // Account
            // ============================================================
            // Відповідає за фінансовий стан трейдера:
            //  - баланс
            //  - заблоковані кошти
            //  - позиції по активах
            // ============================================================
            class Account
            {
            public:
                // --------------------------------------------------------
                // Constructors
                // --------------------------------------------------------
                Account() = default;

                explicit Account(std::int64_t traderId, double initialBalance)
                    : traderId_(traderId),
                      balance_(initialBalance)
                {
                    Validate();
                }

                // --------------------------------------------------------
                // Basic getters
                // --------------------------------------------------------
                std::int64_t TraderId() const noexcept
                {
                    return traderId_;
                }

                double Balance() const noexcept
                {
                    return balance_;
                }

                double LockedBalance() const noexcept
                {
                    return lockedBalance_;
                }

                double AvailableBalance() const noexcept
                {
                    return balance_ - lockedBalance_;
                }

                // --------------------------------------------------------
                // Balance operations
                // --------------------------------------------------------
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

                    if (amount > AvailableBalance())
                        throw std::logic_error("Insufficient available balance");

                    balance_ -= amount;
                }

                // --------------------------------------------------------
                // Lock / unlock funds (for orders)
                // --------------------------------------------------------
                void LockFunds(double amount)
                {
                    if (amount <= 0.0)
                        throw std::invalid_argument("Lock amount must be positive");

                    if (amount > AvailableBalance())
                        throw std::logic_error("Not enough available balance to lock");

                    lockedBalance_ += amount;
                }

                void UnlockFunds(double amount)
                {
                    if (amount <= 0.0)
                        throw std::invalid_argument("Unlock amount must be positive");

                    if (amount > lockedBalance_)
                        throw std::logic_error("Unlock amount exceeds locked balance");

                    lockedBalance_ -= amount;
                }

                // --------------------------------------------------------
                // Asset positions
                // --------------------------------------------------------
                int GetPosition(const std::string &symbol) const
                {
                    auto it = positions_.find(symbol);
                    if (it == positions_.end())
                        return 0;
                    return it->second;
                }

                const std::unordered_map<std::string, int> &Positions() const noexcept
                {
                    return positions_;
                }

                void AddPosition(const std::string &symbol, int quantity)
                {
                    if (symbol.empty())
                        throw std::invalid_argument("Symbol is empty");

                    if (quantity == 0)
                        return;

                    positions_[symbol] += quantity;

                    if (positions_[symbol] == 0)
                        positions_.erase(symbol);
                }

                // --------------------------------------------------------
                // Validation
                // --------------------------------------------------------
                void Validate() const
                {
                    if (traderId_ <= 0)
                        throw std::logic_error("Account traderId must be positive");

                    if (balance_ < 0.0)
                        throw std::logic_error("Account balance cannot be negative");

                    if (lockedBalance_ < 0.0)
                        throw std::logic_error("Locked balance cannot be negative");

                    if (lockedBalance_ > balance_)
                        throw std::logic_error("Locked balance exceeds total balance");
                }

                // --------------------------------------------------------
                // Reset
                // --------------------------------------------------------
                void Clear()
                {
                    balance_ = 0.0;
                    lockedBalance_ = 0.0;
                    positions_.clear();
                }

                // --------------------------------------------------------
                // Debug output
                // --------------------------------------------------------
                friend std::ostream &operator<<(std::ostream &os, const Account &a)
                {
                    os << "Account["
                       << "traderId=" << a.traderId_
                       << ", balance=" << a.balance_
                       << ", locked=" << a.lockedBalance_
                       << ", positions=" << a.positions_.size()
                       << "]";
                    return os;
                }

            private:
                // --------------------------------------------------------
                // Fields
                // --------------------------------------------------------
                std::int64_t traderId_{0};

                double balance_{0.0};
                double lockedBalance_{0.0};

                std::unordered_map<std::string, int> positions_;
            };

        } // namespace Entities
    } // namespace Core
} // namespace TradeSphere
