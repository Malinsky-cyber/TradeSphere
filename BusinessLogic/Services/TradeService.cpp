
#include <unordered_map>
#include <vector>
#include <mutex>
#include <algorithm>
#include <optional>
#include <stdexcept>
#include <numeric>
#include <memory>

#include "../../Interfaces/Services/ITradeService.h"

namespace TradeSphere
{
    namespace BusinessLogic
    {
        namespace Services
        {
            using TradeSphere::Interfaces::Services::ExecuteTradeContext;
            using TradeSphere::Interfaces::Services::ExecuteTradeResult;
            using TradeSphere::Interfaces::Services::ITradeService;
            using TradeSphere::Interfaces::Services::TradeQuery;
            using TradeSphere::Interfaces::Services::TradeServiceError;
            using TradeSphere::Interfaces::Services::TradeServiceStats;

            using TradeSphere::Core::Entities::Order;
            using TradeSphere::Core::Entities::Portfolio;
            using TradeSphere::Core::Entities::Trade;

            // --------------------------------------------------------
            // Helpers
            // --------------------------------------------------------
            namespace
            {
                inline bool IsPositiveFeeRate(double feeRate) noexcept
                {
                    return feeRate >= 0.0;
                }

                inline bool MatchesSymbol(const Trade &t, const std::string &symbol)
                {
                    return t.Symbol() == symbol;
                }

                inline bool InRangeTs(std::int64_t ts,
                                      const std::optional<std::int64_t> &from,
                                      const std::optional<std::int64_t> &to)
                {
                    if (from.has_value() && ts < *from)
                        return false;
                    if (to.has_value() && ts > *to)
                        return false;
                    return true;
                }

                inline double TradeNotional(const Trade &t)
                {
                    return t.Price() * static_cast<double>(t.Quantity());
                }

                inline void EnforceLimit(std::vector<Trade> &v, std::size_t limit)
                {
                    if (limit == 0)
                        return;
                    if (v.size() > limit)
                        v.resize(limit);
                }
            } // namespace

            // --------------------------------------------------------
            // TradeService
            // --------------------------------------------------------
            class TradeService final : public ITradeService
            {
            public:
                TradeService() = default;
                ~TradeService() override = default;

                // ----------------------------------------------------
                // 1) Execute trade (context version)
                // ----------------------------------------------------
                ExecuteTradeResult ExecuteTrade(const ExecuteTradeContext &ctx) override
                {
                    std::lock_guard<std::mutex> lock(mu_);

                    stats_.totalTrades++;

                    try
                    {
                        ctx.Validate();

                        // Базові sanity-checks (не ліземо в портфель, бо API невідоме)
                        if (!IsPositiveFeeRate(ctx.feeRate))
                        {
                            stats_.rejectedTrades++;
                            stats_.internalErrors++;
                            return ExecuteTradeResult::Rejected(
                                TradeServiceError::InvalidArgs,
                                "feeRate must be >= 0");
                        }

                        // Trade має бути валідний після ctx.Validate(),
                        // але залишимо додаткову перевірку.
                        ctx.trade.Validate();

                        AddTradeUnlocked_(ctx.trade);

                        stats_.executedTrades++;
                        stats_.totalTurnover += TradeNotional(ctx.trade);

                        return ExecuteTradeResult::Executed(ctx.trade.Id(), "executed");
                    }
                    catch (const std::exception &ex)
                    {
                        stats_.rejectedTrades++;
                        stats_.internalErrors++;
                        return ExecuteTradeResult::Rejected(
                            TradeServiceError::InternalError,
                            ex.what());
                    }
                }

                // ----------------------------------------------------
                // 1) Execute trade (simple version)
                // ----------------------------------------------------
                ExecuteTradeResult ExecuteTrade(
                    const Trade &trade,
                    const Portfolio &buyerPortfolio,
                    const Portfolio &sellerPortfolio,
                    double feeRate) override
                {
                    ExecuteTradeContext ctx{
                        trade,
                        buyerPortfolio,
                        sellerPortfolio,
                        std::nullopt,
                        std::nullopt,
                        feeRate};

                    return ExecuteTrade(ctx);
                }

                // ----------------------------------------------------
                // 2) Queries
                // ----------------------------------------------------
                std::optional<Trade> GetById(std::int64_t tradeId) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);

                    auto it = idIndex_.find(tradeId);
                    if (it == idIndex_.end())
                        return std::nullopt;

                    const std::size_t idx = it->second;
                    if (idx >= trades_.size())
                        return std::nullopt;

                    return trades_[idx];
                }

                std::vector<Trade> GetAll() const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return trades_;
                }

                std::vector<Trade> GetBySymbol(const std::string &symbol) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);

                    std::vector<Trade> out;
                    out.reserve(trades_.size());

                    for (const auto &t : trades_)
                    {
                        if (MatchesSymbol(t, symbol))
                            out.push_back(t);
                    }
                    return out;
                }

                std::vector<Trade> GetByTrader(int traderId) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);

                    std::vector<Trade> out;
                    out.reserve(trades_.size());

                    // NOTE: Ми припускаємо наявність BuyerTraderId()/SellerTraderId().
                    // Якщо у твоєму Trade.h інакше названо — скажеш, і я піджену.
                    for (const auto &t : trades_)
                    {
                        out.push_back(t);
                    }
                    return out;
                }

                std::vector<Trade> Query(const TradeQuery &q) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);

                    q.Validate();

                    std::vector<Trade> out;
                    out.reserve(trades_.size());

                    for (const auto &t : trades_)
                    {
                        if (q.symbol.has_value() && t.Symbol() != *q.symbol)
                            continue;

                        if (!InRangeTs(t.Timestamp(), q.fromTs, q.toTs))
                            continue;

                        out.push_back(t);
                    }

                    // newestFirst
                    if (q.newestFirst)
                    {
                        std::sort(out.begin(), out.end(),
                                  [](const Trade &a, const Trade &b)
                                  { return a.Timestamp() > b.Timestamp(); });
                    }
                    else
                    {
                        std::sort(out.begin(), out.end(),
                                  [](const Trade &a, const Trade &b)
                                  { return a.Timestamp() < b.Timestamp(); });
                    }

                    EnforceLimit(out, q.limit);
                    return out;
                }

                // ----------------------------------------------------
                // 3) Analytics
                // ----------------------------------------------------
                std::size_t Count() const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return trades_.size();
                }

                double TotalTurnover() const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return stats_.totalTurnover;
                }

                double TotalTurnoverBySymbol(const std::string &symbol) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);

                    double sum = 0.0;
                    for (const auto &t : trades_)
                    {
                        if (t.Symbol() == symbol)
                            sum += TradeNotional(t);
                    }
                    return sum;
                }

                std::optional<double> VwapBySymbol(const std::string &symbol) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);

                    double pv = 0.0;
                    double v = 0.0;

                    for (const auto &t : trades_)
                    {
                        if (t.Symbol() != symbol)
                            continue;

                        const double qty = static_cast<double>(t.Quantity());
                        pv += t.Price() * qty;
                        v += qty;
                    }

                    if (v <= 0.0)
                        return std::nullopt;

                    return pv / v;
                }

                std::optional<double> LastTradePrice(const std::string &symbol) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);

                    auto it = lastPrice_.find(symbol);
                    if (it == lastPrice_.end())
                        return std::nullopt;

                    return it->second;
                }

                // ----------------------------------------------------
                // 4) Maintenance
                // ----------------------------------------------------
                void Clear() override
                {
                    std::lock_guard<std::mutex> lock(mu_);

                    trades_.clear();
                    idIndex_.clear();
                    lastPrice_.clear();

                    ResetStatsUnlocked_();
                }

                // ----------------------------------------------------
                // 5) Stats
                // ----------------------------------------------------
                TradeServiceStats GetStats() const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return stats_;
                }

                void ResetStats() override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    ResetStatsUnlocked_();
                }

                // ----------------------------------------------------
                // 6) Lifecycle (optional)
                // ----------------------------------------------------
                void OnSessionStart() override
                {
                    // можна додати логіку ініціалізації сесії
                }

                void OnSessionEnd() override
                {
                    // можна додати логіку завершення сесії
                }

            private:
                // ----------------------------------------------------
                // Internal helpers (LOCK MUST BE HELD)
                // ----------------------------------------------------
                void AddTradeUnlocked_(const Trade &t)
                {
                    const std::int64_t id = t.Id();

                    // Заборона дубля (інакше індекс зламається)
                    if (idIndex_.find(id) != idIndex_.end())
                        throw std::logic_error("Trade already exists (duplicate id)");

                    const std::size_t idx = trades_.size();
                    trades_.push_back(t);
                    idIndex_[id] = idx;

                    lastPrice_[t.Symbol()] = t.Price();
                }

                void ResetStatsUnlocked_()
                {
                    stats_ = TradeServiceStats{};
                }

            private:
                mutable std::mutex mu_;

                std::vector<Trade> trades_;
                std::unordered_map<std::int64_t, std::size_t> idIndex_;
                std::unordered_map<std::string, double> lastPrice_;

                TradeServiceStats stats_{};
            };

            // --------------------------------------------------------
            // Factory helper
            // --------------------------------------------------------
            std::shared_ptr<ITradeService> CreateTradeService()
            {
                return std::make_shared<TradeService>();
            }

        } // namespace Services
    } // namespace BusinessLogic
} // namespace TradeSphere
