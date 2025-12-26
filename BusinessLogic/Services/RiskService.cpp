#include <cmath>
#include <mutex>
#include <memory>
#include <sstream>
#include <algorithm>
#include <utility>

#include "../../Interfaces/Services/IRiskService.h"

namespace TradeSphere
{
    namespace BusinessLogic
    {
        namespace Services
        {
            using TradeSphere::Interfaces::Services::IRiskService;
            using TradeSphere::Interfaces::Services::OrderRiskContext;
            using TradeSphere::Interfaces::Services::RiskCheckResult;
            using TradeSphere::Interfaces::Services::RiskStats;
            using TradeSphere::Interfaces::Services::RiskType;
            using TradeSphere::Interfaces::Services::TradeRiskContext;
            using TradeSphere::Interfaces::Services::TraderLimits;

            using TradeSphere::Core::Entities::Order;
            using TradeSphere::Core::Entities::Portfolio;
            using TradeSphere::Core::Entities::Trade;

            namespace
            {
                inline bool IsFinite(double v) noexcept
                {
                    return std::isfinite(v);
                }

                inline bool IsFinitePositive(double v) noexcept
                {
                    return std::isfinite(v) && v > 0.0;
                }

                inline std::string Msg(const char *prefix, const std::string &detail = {})
                {
                    std::ostringstream oss;
                    oss << prefix;
                    if (!detail.empty())
                        oss << ": " << detail;
                    return oss.str();
                }

                inline std::string ToStringRiskType(RiskType t)
                {
                    switch (t)
                    {
                    case RiskType::None:
                        return "None";
                    case RiskType::Balance:
                        return "Balance";
                    case RiskType::Asset:
                        return "Asset";
                    case RiskType::Price:
                        return "Price";
                    case RiskType::Quantity:
                        return "Quantity";
                    case RiskType::Exposure:
                        return "Exposure";
                    case RiskType::Leverage:
                        return "Leverage";
                    case RiskType::Market:
                        return "Market";
                    case RiskType::Compliance:
                        return "Compliance";
                    case RiskType::Internal:
                        return "Internal";
                    default:
                        return "Unknown";
                    }
                }

                inline double Abs(double v) noexcept { return v < 0 ? -v : v; }
            }

            class RiskService final : public IRiskService
            {
            public:
                RiskService() = default;
                ~RiskService() override = default;

                RiskCheckResult CheckOrder(const OrderRiskContext &ctx) const override
                {

                    std::lock_guard<std::mutex> lk(mu_);
                    stats_.totalChecks++;

                    try
                    {
                        ctx.Validate();

                        ctx.order.Validate();
                        ctx.portfolio.Validate();

                        const TraderLimits limits = GetLimitsForTrader_NoLock_(ctx.order.TraderId());

                        if (limits.maxOpenOrders > 0 && static_cast<int>(ctx.currentOpenOrders) >= limits.maxOpenOrders)
                        {
                            stats_.rejectedChecks++;
                            stats_.limitRejections++;
                            return RiskCheckResult::Reject(
                                RiskType::Compliance,
                                Msg("Too many open orders",
                                    "limit=" + std::to_string(limits.maxOpenOrders) +
                                        ", current=" + std::to_string(ctx.currentOpenOrders)));
                        }

                        if (limits.maxOrderQuantity > 0 && ctx.order.Quantity() > limits.maxOrderQuantity)
                        {
                            stats_.rejectedChecks++;
                            stats_.limitRejections++;
                            return RiskCheckResult::Reject(
                                RiskType::Quantity,
                                Msg("Order quantity exceeds limit",
                                    "limit=" + std::to_string(limits.maxOrderQuantity) +
                                        ", qty=" + std::to_string(ctx.order.Quantity())));
                        }

                        if (limits.maxOrderNotional > 0.0)
                        {
                            const double notional = ctx.order.Notional();
                            if (!IsFinite(notional) || notional <= 0.0)
                            {
                                stats_.rejectedChecks++;
                                stats_.limitRejections++;
                                return RiskCheckResult::Reject(RiskType::Internal, "Invalid order notional");
                            }

                            if (notional > limits.maxOrderNotional)
                            {
                                stats_.rejectedChecks++;
                                stats_.limitRejections++;
                                return RiskCheckResult::Reject(
                                    RiskType::Compliance,
                                    Msg("Order notional exceeds limit",
                                        "limit=" + std::to_string(limits.maxOrderNotional) +
                                            ", notional=" + std::to_string(notional)));
                            }
                        }

                        if (IsFinitePositive(ctx.marketPrice))
                        {
                            const bool ok = IsPriceReasonable(ctx.order, ctx.marketPrice, 30.0);
                            if (!ok)
                            {
                                stats_.rejectedChecks++;
                                stats_.priceRejections++;
                                return RiskCheckResult::Reject(
                                    RiskType::Price,
                                    Msg("Order price deviates too much from market",
                                        "market=" + std::to_string(ctx.marketPrice) +
                                            ", order=" + std::to_string(ctx.order.Price())));
                            }
                        }

                        if (limits.maxExposure > 0.0)
                        {
                        }

                        return RiskCheckResult::Allow();
                    }
                    catch (const std::exception &ex)
                    {
                        stats_.rejectedChecks++;
                        return RiskCheckResult::Reject(RiskType::Internal, Msg("RiskService::CheckOrder exception", ex.what()));
                    }
                }

                bool CanPlaceOrder(const Order &order, const Portfolio &portfolio) const override
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    stats_.totalChecks++;

                    try
                    {
                        order.Validate();
                        portfolio.Validate();

                        const TraderLimits limits = GetLimitsForTrader_NoLock_(order.TraderId());

                        if (limits.maxOrderQuantity > 0 && order.Quantity() > limits.maxOrderQuantity)
                        {
                            stats_.rejectedChecks++;
                            stats_.limitRejections++;
                            return false;
                        }

                        if (limits.maxOrderNotional > 0.0 && order.Notional() > limits.maxOrderNotional)
                        {
                            stats_.rejectedChecks++;
                            stats_.limitRejections++;
                            return false;
                        }

                        return true;
                    }
                    catch (...)
                    {
                        stats_.rejectedChecks++;
                        return false;
                    }
                }

                RiskCheckResult CheckTrade(const TradeRiskContext &ctx) const override
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    stats_.totalChecks++;

                    try
                    {
                        ctx.Validate();

                        ctx.buyerPortfolio.Validate();
                        ctx.sellerPortfolio.Validate();

                        return RiskCheckResult::Allow();
                    }
                    catch (const std::exception &ex)
                    {
                        stats_.rejectedChecks++;
                        return RiskCheckResult::Reject(RiskType::Internal, Msg("RiskService::CheckTrade exception", ex.what()));
                    }
                }

                TraderLimits GetLimitsForTrader(int traderId) const override
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    return GetLimitsForTrader_NoLock_(traderId);
                }

                void SetLimitsForTrader(int traderId, const TraderLimits &limits) override
                {
                    if (traderId <= 0)
                        throw std::invalid_argument("SetLimitsForTrader: traderId must be positive");

                    std::lock_guard<std::mutex> lk(mu_);
                    limitsByTrader_[traderId] = limits;
                }

                double CalculateExposure(
                    const Portfolio &portfolio,
                    const std::unordered_map<std::string, double> & /*marketPrices*/) const override
                {

                    portfolio.Validate();
                    return 0.0;
                }

                bool CheckExposureLimit(
                    const Portfolio &portfolio,
                    const TraderLimits &limits,
                    const std::unordered_map<std::string, double> &marketPrices) const override
                {
                    portfolio.Validate();

                    if (limits.maxExposure <= 0.0)
                        return true;

                    const double exposure = CalculateExposure(portfolio, marketPrices);
                    if (!IsFinite(exposure))
                        return false;

                    return exposure <= limits.maxExposure;
                }

                bool IsPriceReasonable(
                    const Order &order,
                    double marketPrice,
                    double maxDeviationPercent) const override
                {

                    if (order.IsMarket())
                        return true;

                    if (!IsFinitePositive(marketPrice))
                        return true; // немає ринку — немає порівняння

                    if (maxDeviationPercent < 0.0)
                        throw std::invalid_argument("maxDeviationPercent cannot be negative");

                    const double p = order.Price();
                    if (!IsFinitePositive(p))
                        return false;

                    // deviation% = |p - market| / market * 100
                    const double dev = (Abs(p - marketPrice) / marketPrice) * 100.0;
                    return dev <= maxDeviationPercent;
                }

                RiskStats GetStats() const override
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    return stats_;
                }

                void ResetStats() override
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    stats_ = {};
                }

                void OnSessionStart() override
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    // Можна не скидати ліміти, але stats — зручно
                    stats_ = {};
                }

                void OnSessionEnd() override
                {
                    // no-op
                }

                void Clear() override
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    limitsByTrader_.clear();
                    stats_ = {};
                }

            private:
                TraderLimits GetLimitsForTrader_NoLock_(int traderId) const
                {
                    if (traderId <= 0)
                        return TraderLimits{};

                    auto it = limitsByTrader_.find(traderId);
                    if (it == limitsByTrader_.end())
                        return TraderLimits{};

                    return it->second;
                }

            private:
                mutable std::mutex mu_;
                mutable RiskStats stats_{};
                std::unordered_map<int, TraderLimits> limitsByTrader_;
            };

            std::shared_ptr<IRiskService> CreateRiskService()
            {
                return std::make_shared<RiskService>();
            }

        }
    }
}