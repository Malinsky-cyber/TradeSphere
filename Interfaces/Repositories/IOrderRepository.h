#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include <optional>
#include <stdexcept>
#include <limits>

#include "../../Core/Entities/Order.h"

namespace TradeSphere
{
    namespace Interfaces
    {
        namespace Repositories
        {
            using TradeSphere::Core::Entities::Order;

            // ------------------------------------------------------------
            // Помилки репозиторію (може кидати реалізація)
            // ------------------------------------------------------------
            enum class RepoErrorCode
            {
                None = 0,
                NotFound,
                AlreadyExists,
                InvalidArgument,
                NotSupported,
                InternalError
            };

            struct RepoError final
            {
                RepoErrorCode code{RepoErrorCode::None};
                std::string message;
            };

            // ------------------------------------------------------------
            // Параметри пагінації для великих вибірок
            // ------------------------------------------------------------
            struct PageRequest final
            {
                std::size_t offset{0};
                std::size_t limit{100};

                void Validate() const
                {
                    if (limit == 0)
                        throw std::invalid_argument("PageRequest.limit must be > 0");
                    if (limit > 1000000u)
                        throw std::invalid_argument("PageRequest.limit is too large");
                }
            };

            template <typename T>
            struct PageResult final
            {
                std::vector<T> items;
                std::size_t offset{0};
                std::size_t limit{0};
                std::size_t total{0};
            };

            // ------------------------------------------------------------
            // Поля сортування (для репозиторіїв/БД)
            // ------------------------------------------------------------
            enum class OrderSortField
            {
                Id = 0,
                Timestamp,
                Price,
                Quantity,
                Remaining,
                TraderId
            };

            enum class SortDirection
            {
                Asc = 0,
                Desc = 1
            };

            struct SortSpec final
            {
                OrderSortField field{OrderSortField::Timestamp};
                SortDirection dir{SortDirection::Asc};
            };

            // ------------------------------------------------------------
            // Фільтри (запити) — щоб не робити 100500 методів
            // ------------------------------------------------------------
            struct OrderFilter final
            {
                // базові
                std::optional<std::int64_t> id;
                std::optional<int> traderId;
                std::optional<std::string> symbol;

                // side/type — опційно, щоб не тягнути enum-хедери сюди ще раз
                // (Order уже містить ці типи, тому реалізація може порівнювати)
                std::optional<int> sideAsInt; // 0=Buy,1=Sell (узгоджено з OrderSide)
                std::optional<int> typeAsInt; // 0=Market,1=Limit,... (узгоджено з OrderType)

                // діапазони
                std::optional<double> minPrice;
                std::optional<double> maxPrice;

                std::optional<int> minQty;
                std::optional<int> maxQty;

                std::optional<int> minRemaining;
                std::optional<int> maxRemaining;

                std::optional<std::int64_t> fromTs;
                std::optional<std::int64_t> toTs;

                // чи лише активні (remaining > 0)
                std::optional<bool> activeOnly;

                void Validate() const
                {
                    if (minPrice && maxPrice && *minPrice > *maxPrice)
                        throw std::invalid_argument("OrderFilter: minPrice > maxPrice");

                    if (fromTs && toTs && *fromTs > *toTs)
                        throw std::invalid_argument("OrderFilter: fromTs > toTs");

                    if (minQty && maxQty && *minQty > *maxQty)
                        throw std::invalid_argument("OrderFilter: minQty > maxQty");

                    if (minRemaining && maxRemaining && *minRemaining > *maxRemaining)
                        throw std::invalid_argument("OrderFilter: minRemaining > maxRemaining");
                }
            };

            // ------------------------------------------------------------
            // Снапшот (для симуляцій/відкатів/логування)
            // ------------------------------------------------------------
            struct OrderSnapshot final
            {
                std::int64_t snapshotId{0};
                std::int64_t createdTs{0};
                std::string note;
                std::vector<Order> orders;
            };

            // ------------------------------------------------------------
            // Статистика по ордерах (для аналітики)
            // ------------------------------------------------------------
            struct OrderStats final
            {
                std::size_t totalOrders{0};
                std::size_t activeOrders{0};

                // агрегати
                double totalNotional{0.0};
                double activeNotional{0.0};

                // bounds
                double minPrice{std::numeric_limits<double>::infinity()};
                double maxPrice{0.0};

                int totalQty{0};
                int activeQty{0};
            };

            // ------------------------------------------------------------
            // Параметри оновлення "залишку" без знання внутрішньої моделі
            // ------------------------------------------------------------
            struct RemainingUpdate final
            {
                std::int64_t orderId{0};
                int executedQty{0};      // на скільки виконали
                std::int64_t eventTs{0}; // timestamp події

                void Validate() const
                {
                    if (orderId <= 0)
                        throw std::invalid_argument("RemainingUpdate.orderId must be > 0");
                    if (executedQty <= 0)
                        throw std::invalid_argument("RemainingUpdate.executedQty must be > 0");
                    if (eventTs <= 0)
                        throw std::invalid_argument("RemainingUpdate.eventTs must be > 0");
                }
            };

            // ------------------------------------------------------------
            // Контракт репозиторію
            // ------------------------------------------------------------
            class IOrderRepository
            {
            public:
                virtual ~IOrderRepository() = default;

                // ========================================================
                // 1) CRUD
                // ========================================================

                // Додати ордер. Якщо ID існує — реалізація може кинути.
                virtual void Add(const Order &order) = 0;

                // Оновити ордер повністю (replace semantics).
                virtual void Update(const Order &order) = 0;

                // Видалити ордер.
                virtual void Remove(std::int64_t orderId) = 0;

                // Отримати ордер.
                virtual std::optional<Order> GetById(std::int64_t orderId) const = 0;

                // Перевірити існування.
                virtual bool Exists(std::int64_t orderId) const = 0;

                // ========================================================
                // 2) Bulk reads
                // ========================================================

                virtual std::vector<Order> GetAll() const = 0;

                // Для великих наборів даних — пагінована вибірка
                virtual PageResult<Order> GetAllPaged(const PageRequest &page,
                                                      const SortSpec &sort = {}) const
                {
                    (void)page;
                    (void)sort;
                    throw std::logic_error("GetAllPaged: not supported by this repository");
                }

                virtual std::vector<Order> GetByTrader(int traderId) const = 0;
                virtual std::vector<Order> GetBySymbol(const std::string &symbol) const = 0;

                // Активні = remaining > 0
                virtual std::vector<Order> GetActive() const = 0;
                virtual std::vector<Order> GetActiveBySymbol(const std::string &symbol) const = 0;

                // ========================================================
                // 3) Query by filter (універсальний запит)
                // ========================================================

                virtual std::vector<Order> Query(const OrderFilter &filter,
                                                 const SortSpec &sort = {}) const
                {
                    (void)filter;
                    (void)sort;
                    throw std::logic_error("Query: not supported by this repository");
                }

                virtual PageResult<Order> QueryPaged(const OrderFilter &filter,
                                                     const PageRequest &page,
                                                     const SortSpec &sort = {}) const
                {
                    (void)filter;
                    (void)page;
                    (void)sort;
                    throw std::logic_error("QueryPaged: not supported by this repository");
                }

                // ========================================================
                // 4) OrderBook helpers
                // ========================================================

                // Buy та Sell по символу
                virtual std::vector<Order> GetBuyOrders(const std::string &symbol) const = 0;
                virtual std::vector<Order> GetSellOrders(const std::string &symbol) const = 0;

                // Найкращі котирування
                virtual std::optional<Order> GetBestBuy(const std::string &symbol) const = 0;
                virtual std::optional<Order> GetBestSell(const std::string &symbol) const = 0;

                // Глибина книги: топ-N buy/sell (опційно)
                virtual std::vector<Order> GetTopBuys(const std::string &symbol, std::size_t n) const
                {
                    (void)symbol;
                    (void)n;
                    throw std::logic_error("GetTopBuys: not supported by this repository");
                }

                virtual std::vector<Order> GetTopSells(const std::string &symbol, std::size_t n) const
                {
                    (void)symbol;
                    (void)n;
                    throw std::logic_error("GetTopSells: not supported by this repository");
                }

                // ========================================================
                // 5) Mutations for execution flow
                // ========================================================

                // Зменшити remaining на executedQty (часткове виконання)
                virtual void ReduceRemaining(const RemainingUpdate &upd) = 0;

                // Примусово закрити ордер (remaining=0)
                virtual void Close(std::int64_t orderId, std::int64_t eventTs) = 0;

                // Скасувати ордер (для симуляції можна трактувати як Close)
                virtual void Cancel(std::int64_t orderId, std::int64_t eventTs)
                {
                    Close(orderId, eventTs);
                }

                // ========================================================
                // 6) Range helpers (часто потрібні)
                // ========================================================

                virtual std::vector<Order> GetByPriceRange(const std::string &symbol,
                                                           double minPrice,
                                                           double maxPrice) const = 0;

                virtual std::vector<Order> GetByTimeRange(std::int64_t fromTs,
                                                          std::int64_t toTs) const = 0;

                // ========================================================
                // 7) Stats / analytics
                // ========================================================

                virtual std::size_t Count() const = 0;
                virtual std::size_t CountActive() const = 0;

                virtual int TotalQuantityBySymbol(const std::string &symbol) const = 0;
                virtual double TotalNotionalBySymbol(const std::string &symbol) const = 0;

                // Розширена статистика (опційно)
                virtual OrderStats ComputeStats(const OrderFilter &filter = {}) const
                {
                    (void)filter;
                    throw std::logic_error("ComputeStats: not supported by this repository");
                }

                // ========================================================
                // 8) Maintenance / mass operations
                // ========================================================

                virtual void Clear() = 0;
                virtual void ClearByTrader(int traderId) = 0;
                virtual void ClearBySymbol(const std::string &symbol) = 0;

                // ========================================================
                // 9) Integrity & debugging
                // ========================================================

                virtual bool ValidateIntegrity() const = 0;

                // Опційно: повернути опис останньої помилки (якщо реалізація веде стан)
                virtual std::optional<RepoError> LastError() const
                {
                    return std::nullopt;
                }

                // ========================================================
                // 10) Snapshotting (опційно)
                // ========================================================

                virtual std::optional<OrderSnapshot> CreateSnapshot(std::int64_t snapshotId,
                                                                    std::int64_t ts,
                                                                    const std::string &note = "")
                {
                    (void)snapshotId;
                    (void)ts;
                    (void)note;
                    return std::nullopt; // за замовчуванням не підтримується
                }

                virtual bool RestoreSnapshot(const OrderSnapshot &snapshot)
                {
                    (void)snapshot;
                    return false; // за замовчуванням не підтримується
                }

                // ========================================================
                // 11) Optional transactional API (for DB)
                // ========================================================

                virtual void BeginTransaction()
                {
                    // default: no-op
                }

                virtual void Commit()
                {
                    // default: no-op
                }

                virtual void Rollback()
                {
                    // default: no-op
                }

                // ========================================================
                // 12) Optional flush / sync API
                // ========================================================

                virtual void Flush()
                {
                    // default: no-op
                }
            };

        } // namespace Repositories
    } // namespace Interfaces
} // namespace TradeSphere
