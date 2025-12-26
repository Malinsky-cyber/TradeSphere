#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include <optional>
#include <stdexcept>
#include <limits>

#include "../../Core/Entities/Trade.h"

namespace TradeSphere
{
    namespace Interfaces
    {
        namespace Repositories
        {
            using TradeSphere::Core::Entities::Trade;
            using TradeSphere::Core::Enums::TradeStatus;

            // ============================================================
            // Помилки репозиторію
            // ============================================================
            enum class TradeRepoErrorCode
            {
                None = 0,
                NotFound,
                AlreadyExists,
                InvalidArgument,
                InvalidState,
                NotSupported,
                InternalError
            };

            struct TradeRepoError final
            {
                TradeRepoErrorCode code{TradeRepoErrorCode::None};
                std::string message;
            };

            // ============================================================
            // Пагінація
            // ============================================================
            struct TradePageRequest final
            {
                std::size_t offset{0};
                std::size_t limit{100};

                void Validate() const
                {
                    if (limit == 0)
                        throw std::invalid_argument("TradePageRequest.limit must be > 0");
                    if (limit > 1'000'000u)
                        throw std::invalid_argument("TradePageRequest.limit too large");
                }
            };

            template <typename T>
            struct TradePageResult final
            {
                std::vector<T> items;
                std::size_t offset{0};
                std::size_t limit{0};
                std::size_t total{0};
            };

            // ============================================================
            // Сортування
            // ============================================================
            enum class TradeSortField
            {
                Id = 0,
                Timestamp,
                Price,
                Quantity,
                Status,
                Symbol
            };

            enum class TradeSortDirection
            {
                Asc = 0,
                Desc = 1
            };

            struct TradeSortSpec final
            {
                TradeSortField field{TradeSortField::Timestamp};
                TradeSortDirection direction{TradeSortDirection::Asc};
            };

            // ============================================================
            // Фільтр угод
            // ============================================================
            struct TradeFilter final
            {
                std::optional<std::int64_t> id;
                std::optional<std::string> symbol;

                std::optional<std::int64_t> buyOrderId;
                std::optional<std::int64_t> sellOrderId;

                std::optional<TradeStatus> status;

                std::optional<double> minPrice;
                std::optional<double> maxPrice;

                std::optional<int> minQuantity;
                std::optional<int> maxQuantity;

                std::optional<std::int64_t> fromTs;
                std::optional<std::int64_t> toTs;

                void Validate() const
                {
                    if (minPrice && maxPrice && *minPrice > *maxPrice)
                        throw std::invalid_argument("TradeFilter: minPrice > maxPrice");

                    if (minQuantity && maxQuantity && *minQuantity > *maxQuantity)
                        throw std::invalid_argument("TradeFilter: minQuantity > maxQuantity");

                    if (fromTs && toTs && *fromTs > *toTs)
                        throw std::invalid_argument("TradeFilter: fromTs > toTs");
                }
            };

            // ============================================================
            // Снапшот угод
            // ============================================================
            struct TradeSnapshot final
            {
                std::int64_t snapshotId{0};
                std::int64_t createdTs{0};
                std::string note;
                std::vector<Trade> trades;
            };

            // ============================================================
            // Статистика по угодах
            // ============================================================
            struct TradeStats final
            {
                std::size_t totalTrades{0};
                std::size_t activeTrades{0};
                std::size_t settledTrades{0};

                double totalNotional{0.0};
                double avgPrice{0.0};

                double minPrice{std::numeric_limits<double>::infinity()};
                double maxPrice{0.0};

                int totalQuantity{0};
            };

            // ============================================================
            // Оновлення статусу (без доступу до Trade напряму)
            // ============================================================
            struct TradeStatusUpdate final
            {
                std::int64_t tradeId{0};
                TradeStatus newStatus{TradeStatus::Created};
                std::int64_t eventTs{0};

                void Validate() const
                {
                    if (tradeId <= 0)
                        throw std::invalid_argument("TradeStatusUpdate.tradeId must be > 0");
                    if (eventTs <= 0)
                        throw std::invalid_argument("TradeStatusUpdate.eventTs must be > 0");
                }
            };

            // ============================================================
            // Інтерфейс репозиторію
            // ============================================================
            class ITradeRepository
            {
            public:
                virtual ~ITradeRepository() = default;

                // --------------------------------------------------------
                // 1. CRUD
                // --------------------------------------------------------
                virtual void Add(const Trade &trade) = 0;
                virtual void Update(const Trade &trade) = 0;
                virtual void Remove(std::int64_t tradeId) = 0;

                virtual std::optional<Trade> GetById(std::int64_t tradeId) const = 0;
                virtual bool Exists(std::int64_t tradeId) const = 0;

                // --------------------------------------------------------
                // 2. Bulk read
                // --------------------------------------------------------
                virtual std::vector<Trade> GetAll() const = 0;

                virtual TradePageResult<Trade> GetAllPaged(
                    const TradePageRequest &page,
                    const TradeSortSpec &sort = {}) const
                {
                    (void)page;
                    (void)sort;
                    throw std::logic_error("GetAllPaged not supported");
                }

                // --------------------------------------------------------
                // 3. Query
                // --------------------------------------------------------
                virtual std::vector<Trade> Query(
                    const TradeFilter &filter,
                    const TradeSortSpec &sort = {}) const
                {
                    (void)filter;
                    (void)sort;
                    throw std::logic_error("Query not supported");
                }

                virtual TradePageResult<Trade> QueryPaged(
                    const TradeFilter &filter,
                    const TradePageRequest &page,
                    const TradeSortSpec &sort = {}) const
                {
                    (void)filter;
                    (void)page;
                    (void)sort;
                    throw std::logic_error("QueryPaged not supported");
                }

                // --------------------------------------------------------
                // 4. Спеціалізовані вибірки
                // --------------------------------------------------------
                virtual std::vector<Trade> GetBySymbol(const std::string &symbol) const = 0;
                virtual std::vector<Trade> GetByStatus(TradeStatus status) const = 0;

                virtual std::vector<Trade> GetByOrderId(std::int64_t orderId) const = 0;

                virtual std::vector<Trade> GetByTimeRange(
                    std::int64_t fromTs,
                    std::int64_t toTs) const = 0;

                // --------------------------------------------------------
                // 5. Операції зі статусом
                // --------------------------------------------------------
                virtual void UpdateStatus(const TradeStatusUpdate &upd) = 0;

                virtual void MarkSettled(std::int64_t tradeId, std::int64_t ts)
                {
                    TradeStatusUpdate u{tradeId, TradeStatus::Settled, ts};
                    UpdateStatus(u);
                }

                // --------------------------------------------------------
                // 6. Аналітика
                // --------------------------------------------------------
                virtual std::size_t Count() const = 0;
                virtual std::size_t CountByStatus(TradeStatus status) const = 0;

                virtual double TotalNotionalBySymbol(const std::string &symbol) const = 0;

                virtual TradeStats ComputeStats(const TradeFilter &filter = {}) const
                {
                    (void)filter;
                    throw std::logic_error("ComputeStats not supported");
                }

                // --------------------------------------------------------
                // 7. Maintenance
                // --------------------------------------------------------
                virtual void Clear() = 0;
                virtual void ClearBySymbol(const std::string &symbol) = 0;

                // --------------------------------------------------------
                // 8. Integrity / debug
                // --------------------------------------------------------
                virtual bool ValidateIntegrity() const = 0;

                virtual std::optional<TradeRepoError> LastError() const
                {
                    return std::nullopt;
                }

                // --------------------------------------------------------
                // 9. Snapshotting
                // --------------------------------------------------------
                virtual std::optional<TradeSnapshot> CreateSnapshot(
                    std::int64_t snapshotId,
                    std::int64_t ts,
                    const std::string &note = "")
                {
                    (void)snapshotId;
                    (void)ts;
                    (void)note;
                    return std::nullopt;
                }

                virtual bool RestoreSnapshot(const TradeSnapshot &snapshot)
                {
                    (void)snapshot;
                    return false;
                }

                // --------------------------------------------------------
                // 10. Transactional / flush API
                // --------------------------------------------------------
                virtual void BeginTransaction() {}
                virtual void Commit() {}
                virtual void Rollback() {}
                virtual void Flush() {}
            };

        } // namespace Repositories
    } // namespace Interfaces
} // namespace TradeSphere
