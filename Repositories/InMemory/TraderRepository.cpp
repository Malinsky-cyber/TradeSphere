
#include <unordered_map>
#include <numeric>
#include <mutex>
#include <stdexcept>
#include <memory>

#include "../../Interfaces/Repositories/ITraderRepository.h"

namespace TradeSphere
{
    namespace BusinessLogic
    {
        namespace Repositories
        {

            using TradeSphere::Interfaces::Repositories::ITraderRepository;
            using TradeSphere::Interfaces::Repositories::TraderSnapshot;

            // --------------------------------------------------------
            // InMemoryTraderRepository
            // --------------------------------------------------------
            class InMemoryTraderRepository final : public ITraderRepository
            {
            public:
                InMemoryTraderRepository() = default;
                ~InMemoryTraderRepository() override = default;

                // ----------------------------------------------------
                // CRUD
                // ----------------------------------------------------
                void Add(const TraderSnapshot &trader) override
                {
                    std::lock_guard<std::mutex> lock(mu_);

                    if (!trader.IsValid())
                        throw std::logic_error("TraderSnapshot is invalid");

                    if (traders_.count(trader.traderId) != 0)
                        throw std::logic_error("Trader already exists");

                    traders_.emplace(trader.traderId, trader);
                }

                void Remove(int traderId) override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    traders_.erase(traderId);
                }

                void Clear() override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    traders_.clear();
                }

                // ----------------------------------------------------
                // Queries
                // ----------------------------------------------------
                bool Exists(int traderId) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return traders_.count(traderId) != 0;
                }

                std::optional<TraderSnapshot>
                GetById(int traderId) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    auto it = traders_.find(traderId);
                    if (it == traders_.end())
                        return std::nullopt;
                    return it->second;
                }

                std::vector<TraderSnapshot>
                GetAll() const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    std::vector<TraderSnapshot> result;
                    result.reserve(traders_.size());
                    for (const auto &kv : traders_)
                        result.push_back(kv.second);
                    return result;
                }

                std::vector<TraderSnapshot>
                GetActive() const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    std::vector<TraderSnapshot> result;
                    for (const auto &kv : traders_)
                    {
                        if (kv.second.active)
                            result.push_back(kv.second);
                    }
                    return result;
                }

                // ----------------------------------------------------
                // Updates
                // ----------------------------------------------------
                void UpdateBalance(int traderId, double newBalance) override
                {
                    std::lock_guard<std::mutex> lock(mu_);

                    if (newBalance < 0.0)
                        throw std::logic_error("Balance cannot be negative");

                    auto &trader = GetRef_(traderId);
                    trader.balance = newBalance;
                }

                void UpdateEquity(int traderId, double newEquity) override
                {
                    std::lock_guard<std::mutex> lock(mu_);

                    auto &trader = GetRef_(traderId);
                    trader.equity = newEquity;
                }

                void Activate(int traderId) override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    GetRef_(traderId).active = true;
                }

                void Deactivate(int traderId) override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    GetRef_(traderId).active = false;
                }

                // ----------------------------------------------------
                // Financial helpers
                // ----------------------------------------------------
                double GetBalance(int traderId) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return GetConstRef_(traderId).balance;
                }

                double GetEquity(int traderId) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return GetConstRef_(traderId).equity;
                }

                bool HasSufficientBalance(
                    int traderId,
                    double requiredAmount) const override
                {
                    if (requiredAmount <= 0.0)
                        return true;

                    std::lock_guard<std::mutex> lock(mu_);
                    return GetConstRef_(traderId).balance >= requiredAmount;
                }

                // ----------------------------------------------------
                // Analytics
                // ----------------------------------------------------
                std::size_t Count() const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return traders_.size();
                }

                std::size_t CountActive() const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    std::size_t cnt = 0;
                    for (const auto &kv : traders_)
                        if (kv.second.active)
                            ++cnt;
                    return cnt;
                }

                double TotalBalance() const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    double sum = 0.0;
                    for (const auto &kv : traders_)
                        sum += kv.second.balance;
                    return sum;
                }

                double TotalEquity() const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    double sum = 0.0;
                    for (const auto &kv : traders_)
                        sum += kv.second.equity;
                    return sum;
                }

                // ----------------------------------------------------
                // Validation / integrity
                // ----------------------------------------------------
                bool ValidateIntegrity() const override
                {
                    std::lock_guard<std::mutex> lock(mu_);

                    for (const auto &kv : traders_)
                    {
                        if (!kv.second.IsValid())
                            return false;

                        if (kv.second.balance < 0.0)
                            return false;
                    }
                    return true;
                }

                // ----------------------------------------------------
                // Transactions (no-op)
                // ----------------------------------------------------
                void BeginTransaction() override {}
                void Commit() override {}
                void Rollback() override {}

            private:
                // ----------------------------------------------------
                // Helpers
                // ----------------------------------------------------
                TraderSnapshot &GetRef_(int traderId)
                {
                    auto it = traders_.find(traderId);
                    if (it == traders_.end())
                        throw std::logic_error("Trader not found");
                    return it->second;
                }

                const TraderSnapshot &GetConstRef_(int traderId) const
                {
                    auto it = traders_.find(traderId);
                    if (it == traders_.end())
                        throw std::logic_error("Trader not found");
                    return it->second;
                }

            private:
                mutable std::mutex mu_;
                std::unordered_map<int, TraderSnapshot> traders_;
            };

            // --------------------------------------------------------
            // Factory helper
            // --------------------------------------------------------
            std::shared_ptr<ITraderRepository>
            CreateInMemoryTraderRepository()
            {
                return std::make_shared<InMemoryTraderRepository>();
            }

        } // namespace Repositories
    } // namespace BusinessLogic
} // namespace TradeSphere
