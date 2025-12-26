#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <optional>

namespace TradeSphere
{
    namespace Interfaces
    {
        namespace Repositories
        {

            // --------------------------------------------------------
            // Trader snapshot (мінімальна DTO-модель)
            // --------------------------------------------------------
            struct TraderSnapshot
            {
                int traderId{0};
                std::string name;
                double balance{0.0};
                double equity{0.0};
                bool active{true};

                bool IsValid() const noexcept
                {
                    return traderId > 0 && !name.empty();
                }
            };

            // --------------------------------------------------------
            // ITraderRepository
            // --------------------------------------------------------
            class ITraderRepository
            {
            public:
                virtual ~ITraderRepository() = default;

                // ----------------------------------------------------
                // CRUD
                // ----------------------------------------------------
                virtual void Add(const TraderSnapshot &trader) = 0;

                virtual void Remove(int traderId) = 0;

                virtual void Clear() = 0;

                // ----------------------------------------------------
                // Queries
                // ----------------------------------------------------
                virtual bool Exists(int traderId) const = 0;

                virtual std::optional<TraderSnapshot>
                GetById(int traderId) const = 0;

                virtual std::vector<TraderSnapshot>
                GetAll() const = 0;

                virtual std::vector<TraderSnapshot>
                GetActive() const = 0;

                // ----------------------------------------------------
                // Updates
                // ----------------------------------------------------
                virtual void UpdateBalance(int traderId, double newBalance) = 0;

                virtual void UpdateEquity(int traderId, double newEquity) = 0;

                virtual void Activate(int traderId) = 0;

                virtual void Deactivate(int traderId) = 0;

                // ----------------------------------------------------
                // Financial helpers
                // ----------------------------------------------------
                virtual double GetBalance(int traderId) const = 0;

                virtual double GetEquity(int traderId) const = 0;

                virtual bool HasSufficientBalance(
                    int traderId,
                    double requiredAmount) const = 0;

                // ----------------------------------------------------
                // Analytics
                // ----------------------------------------------------
                virtual std::size_t Count() const = 0;

                virtual std::size_t CountActive() const = 0;

                virtual double TotalBalance() const = 0;

                virtual double TotalEquity() const = 0;

                // ----------------------------------------------------
                // Validation / integrity
                // ----------------------------------------------------
                virtual bool ValidateIntegrity() const = 0;

                // ----------------------------------------------------
                // Transactions (optional)
                // ----------------------------------------------------
                virtual void BeginTransaction() = 0;
                virtual void Commit() = 0;
                virtual void Rollback() = 0;
            };

        } // namespace Repositories
    } // namespace Interfaces
} // namespace TradeSphere
