// Repositories/InMemory/OrderRepository.cpp

#include <unordered_map>
#include <vector>
#include <mutex>
#include <algorithm>
#include <optional>
#include <stdexcept>
#include <memory>
#include <cctype>

#include "../../Interfaces/Repositories/IOrderRepository.h"
#include "../../Core/Entities/Order.h"
namespace TradeSphere
{
    namespace BusinessLogic
    {
        namespace Repositories
        {
            using TradeSphere::Core::Entities::Order;

            using TradeSphere::Interfaces::Repositories::IOrderRepository;
            using TradeSphere::Interfaces::Repositories::OrderFilter;
            using TradeSphere::Interfaces::Repositories::OrderSortField;
            using TradeSphere::Interfaces::Repositories::PageRequest;
            using TradeSphere::Interfaces::Repositories::PageResult;
            using TradeSphere::Interfaces::Repositories::RemainingUpdate;
            using TradeSphere::Interfaces::Repositories::SortDirection;
            using TradeSphere::Interfaces::Repositories::SortSpec;

            // --------------------------------------------------------
            // helpers (sorting/filtering)
            // --------------------------------------------------------
            namespace
            {
                inline bool IsActive_(const Order &o)
                {
                    return o.Remaining() > 0;
                }

                inline void ApplySort_(std::vector<Order> &v, const SortSpec &sort)
                {
                    auto cmpAsc = [&](const Order &a, const Order &b)
                    {
                        switch (sort.field)
                        {
                        case OrderSortField::Id:
                            return a.Id() < b.Id();
                        case OrderSortField::Timestamp:
                            return a.Timestamp() < b.Timestamp();
                        case OrderSortField::Price:
                            return a.Price() < b.Price();
                        case OrderSortField::Quantity:
                            return a.Quantity() < b.Quantity();
                        case OrderSortField::Remaining:
                            return a.Remaining() < b.Remaining();
                        case OrderSortField::TraderId:
                            return a.TraderId() < b.TraderId();
                        default:
                            return a.Timestamp() < b.Timestamp();
                        }
                    };

                    std::sort(v.begin(), v.end(),
                              [&](const Order &a, const Order &b)
                              {
                                  const bool asc = (sort.dir == SortDirection::Asc);
                                  return asc ? cmpAsc(a, b) : cmpAsc(b, a);
                              });
                }

                inline bool PassFilter_(const Order &o, const OrderFilter &f)
                {
                    // validate constraints already in f.Validate() (if caller did)

                    if (f.id && o.Id() != *f.id)
                        return false;

                    if (f.traderId && o.TraderId() != *f.traderId)
                        return false;

                    if (f.symbol && o.Symbol() != *f.symbol)
                        return false;

                    // side/type as int are optional in interface (depends on your Order API)
                    // We'll only apply them if Order exposes Side/Type via ints.
                    if (f.sideAsInt)
                    {
                        const int side = o.IsBuy() ? 0 : 1; // 0=Buy, 1=Sell
                        if (side != *f.sideAsInt)
                            return false;
                    }

                    // If you have OrderType in Order — you can map it here.
                    // For safety, we skip applying typeAsInt because Order API may differ.

                    if (f.minPrice && o.Price() < *f.minPrice)
                        return false;
                    if (f.maxPrice && o.Price() > *f.maxPrice)
                        return false;

                    if (f.minQty && o.Quantity() < *f.minQty)
                        return false;
                    if (f.maxQty && o.Quantity() > *f.maxQty)
                        return false;

                    if (f.minRemaining && o.Remaining() < *f.minRemaining)
                        return false;
                    if (f.maxRemaining && o.Remaining() > *f.maxRemaining)
                        return false;

                    if (f.fromTs && o.Timestamp() < *f.fromTs)
                        return false;
                    if (f.toTs && o.Timestamp() > *f.toTs)
                        return false;

                    if (f.activeOnly && *f.activeOnly)
                    {
                        if (!IsActive_(o))
                            return false;
                    }

                    return true;
                }
            } // namespace

            // --------------------------------------------------------
            // InMemoryOrderRepository
            // --------------------------------------------------------
            class InMemoryOrderRepository final : public IOrderRepository
            {
            public:
                InMemoryOrderRepository() = default;
                ~InMemoryOrderRepository() override = default;

                // ====================================================
                // 1) CRUD
                // ====================================================
                void Add(const Order &order) override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    order.Validate();

                    if (orders_.count(order.Id()))
                        throw std::logic_error("Order already exists");

                    orders_.emplace(order.Id(), order);
                }

                void Update(const Order &order) override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    order.Validate();

                    auto it = orders_.find(order.Id());
                    if (it == orders_.end())
                        throw std::logic_error("Order not found");

                    it->second = order;
                }

                void Remove(std::int64_t orderId) override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    orders_.erase(orderId);
                }

                std::optional<Order> GetById(std::int64_t orderId) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    auto it = orders_.find(orderId);
                    if (it == orders_.end())
                        return std::nullopt;
                    return it->second;
                }

                bool Exists(std::int64_t orderId) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return orders_.count(orderId) != 0;
                }

                // ====================================================
                // 2) Bulk reads
                // ====================================================
                std::vector<Order> GetAll() const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return CollectUnlocked_([](const Order &)
                                            { return true; });
                }

                PageResult<Order> GetAllPaged(const PageRequest &page,
                                              const SortSpec &sort = {}) const override
                {
                    page.Validate();

                    std::lock_guard<std::mutex> lock(mu_);
                    std::vector<Order> all = CollectUnlocked_([](const Order &)
                                                              { return true; });
                    ApplySort_(all, sort);

                    PageResult<Order> out;
                    out.total = all.size();
                    out.offset = page.offset;
                    out.limit = page.limit;

                    if (page.offset >= all.size())
                        return out;

                    const std::size_t end = std::min(all.size(), page.offset + page.limit);
                    out.items.assign(all.begin() + static_cast<std::ptrdiff_t>(page.offset),
                                     all.begin() + static_cast<std::ptrdiff_t>(end));
                    return out;
                }

                std::vector<Order> GetByTrader(int traderId) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return CollectUnlocked_([&](const Order &o)
                                            { return o.TraderId() == traderId; });
                }

                std::vector<Order> GetBySymbol(const std::string &symbol) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return CollectUnlocked_([&](const Order &o)
                                            { return o.Symbol() == symbol; });
                }

                std::vector<Order> GetActive() const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return CollectUnlocked_([](const Order &o)
                                            { return IsActive_(o); });
                }

                std::vector<Order> GetActiveBySymbol(const std::string &symbol) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return CollectUnlocked_([&](const Order &o)
                                            { return o.Symbol() == symbol && IsActive_(o); });
                }

                // ====================================================
                // 3) Query by filter
                // ====================================================
                std::vector<Order> Query(const OrderFilter &filter,
                                         const SortSpec &sort = {}) const override
                {
                    filter.Validate();

                    std::lock_guard<std::mutex> lock(mu_);
                    std::vector<Order> out;
                    out.reserve(orders_.size());

                    for (const auto &kv : orders_)
                        if (PassFilter_(kv.second, filter))
                            out.push_back(kv.second);

                    ApplySort_(out, sort);
                    return out;
                }

                PageResult<Order> QueryPaged(const OrderFilter &filter,
                                             const PageRequest &page,
                                             const SortSpec &sort = {}) const override
                {
                    filter.Validate();
                    page.Validate();

                    std::vector<Order> all = Query(filter, sort);

                    PageResult<Order> out;
                    out.total = all.size();
                    out.offset = page.offset;
                    out.limit = page.limit;

                    if (page.offset >= all.size())
                        return out;

                    const std::size_t end = std::min(all.size(), page.offset + page.limit);
                    out.items.assign(all.begin() + static_cast<std::ptrdiff_t>(page.offset),
                                     all.begin() + static_cast<std::ptrdiff_t>(end));
                    return out;
                }

                // ====================================================
                // 4) OrderBook helpers
                // ====================================================
                std::vector<Order> GetBuyOrders(const std::string &symbol) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return CollectUnlocked_([&](const Order &o)
                                            { return o.Symbol() == symbol && o.IsBuy(); });
                }

                std::vector<Order> GetSellOrders(const std::string &symbol) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return CollectUnlocked_([&](const Order &o)
                                            { return o.Symbol() == symbol && o.IsSell(); });
                }

                std::optional<Order> GetBestBuy(const std::string &symbol) const override
                {
                    auto buys = GetBuyOrders(symbol);
                    if (buys.empty())
                        return std::nullopt;

                    return *std::max_element(buys.begin(), buys.end(),
                                             [](const Order &a, const Order &b)
                                             { return a.Price() < b.Price(); });
                }

                std::optional<Order> GetBestSell(const std::string &symbol) const override
                {
                    auto sells = GetSellOrders(symbol);
                    if (sells.empty())
                        return std::nullopt;

                    return *std::min_element(sells.begin(), sells.end(),
                                             [](const Order &a, const Order &b)
                                             { return a.Price() < b.Price(); });
                }

                std::vector<Order> GetTopBuys(const std::string &symbol, std::size_t n) const override
                {
                    auto v = GetBuyOrders(symbol);
                    std::sort(v.begin(), v.end(),
                              [](const Order &a, const Order &b)
                              { return a.Price() > b.Price(); });

                    if (v.size() > n)
                        v.resize(n);
                    return v;
                }

                std::vector<Order> GetTopSells(const std::string &symbol, std::size_t n) const override
                {
                    auto v = GetSellOrders(symbol);
                    std::sort(v.begin(), v.end(),
                              [](const Order &a, const Order &b)
                              { return a.Price() < b.Price(); });

                    if (v.size() > n)
                        v.resize(n);
                    return v;
                }

                // ====================================================
                // 5) Mutations for execution flow
                // ====================================================
                void ReduceRemaining(const RemainingUpdate &upd) override
                {
                    upd.Validate();

                    std::lock_guard<std::mutex> lock(mu_);
                    auto it = orders_.find(upd.orderId);
                    if (it == orders_.end())
                        throw std::logic_error("Order not found");

                    it->second.Reduce(upd.executedQty);
                }

                void Close(std::int64_t orderId, std::int64_t /*eventTs*/) override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    auto it = orders_.find(orderId);
                    if (it == orders_.end())
                        throw std::logic_error("Order not found");

                    it->second.Reduce(it->second.Remaining());
                }

                // ====================================================
                // 6) Range helpers
                // ====================================================
                std::vector<Order> GetByPriceRange(const std::string &symbol,
                                                   double minPrice,
                                                   double maxPrice) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return CollectUnlocked_([&](const Order &o)
                                            { return o.Symbol() == symbol &&
                                                     o.Price() >= minPrice &&
                                                     o.Price() <= maxPrice; });
                }

                std::vector<Order> GetByTimeRange(std::int64_t fromTs,
                                                  std::int64_t toTs) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return CollectUnlocked_([&](const Order &o)
                                            { return o.Timestamp() >= fromTs &&
                                                     o.Timestamp() <= toTs; });
                }

                // ====================================================
                // 7) Stats / analytics
                // ====================================================
                std::size_t Count() const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    return orders_.size();
                }

                std::size_t CountActive() const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    std::size_t c = 0;
                    for (const auto &kv : orders_)
                        if (IsActive_(kv.second))
                            ++c;
                    return c;
                }

                int TotalQuantityBySymbol(const std::string &symbol) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    int sum = 0;
                    for (const auto &kv : orders_)
                        if (kv.second.Symbol() == symbol)
                            sum += kv.second.Quantity();
                    return sum;
                }

                double TotalNotionalBySymbol(const std::string &symbol) const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    double sum = 0.0;
                    for (const auto &kv : orders_)
                    {
                        const auto &o = kv.second;
                        if (o.Symbol() == symbol)
                            sum += (o.Price() * static_cast<double>(o.Quantity()));
                    }
                    return sum;
                }

                // ====================================================
                // 8) Maintenance / mass operations
                // ====================================================
                void Clear() override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    orders_.clear();
                }

                void ClearByTrader(int traderId) override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    EraseIfUnlocked_([&](const Order &o)
                                     { return o.TraderId() == traderId; });
                }

                void ClearBySymbol(const std::string &symbol) override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    EraseIfUnlocked_([&](const Order &o)
                                     { return o.Symbol() == symbol; });
                }

                // ====================================================
                // 9) Integrity & debugging
                // ====================================================
                bool ValidateIntegrity() const override
                {
                    std::lock_guard<std::mutex> lock(mu_);
                    try
                    {
                        for (const auto &kv : orders_)
                            kv.second.Validate();
                        return true;
                    }
                    catch (...)
                    {
                        return false;
                    }
                }

            private:
                template <typename Pred>
                std::vector<Order> CollectUnlocked_(Pred p) const
                {
                    std::vector<Order> out;
                    out.reserve(orders_.size());
                    for (const auto &kv : orders_)
                        if (p(kv.second))
                            out.push_back(kv.second);
                    return out;
                }

                template <typename Pred>
                void EraseIfUnlocked_(Pred p)
                {
                    for (auto it = orders_.begin(); it != orders_.end();)
                    {
                        if (p(it->second))
                            it = orders_.erase(it);
                        else
                            ++it;
                    }
                }

            private:
                mutable std::mutex mu_;
                std::unordered_map<std::int64_t, Order> orders_;
            };

            // --------------------------------------------------------
            // Factory
            // --------------------------------------------------------
            std::shared_ptr<IOrderRepository> CreateInMemoryOrderRepository()
            {
                return std::make_shared<InMemoryOrderRepository>();
            }

        } // namespace Repositories
    } // namespace BusinessLogic
} // namespace TradeSphere
