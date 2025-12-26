#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include <optional>
#include <stdexcept>
#include <functional>
#include <unordered_map>
#include <limits>

#include "../../Core/Entities/Order.h"
#include "../../Core/Entities/Trade.h"

namespace TradeSphere
{
    namespace Interfaces
    {
        namespace Services
        {
            using TradeSphere::Core::Entities::Order;
            using TradeSphere::Core::Entities::Trade;

            // ============================================================
            // 1) Загальні типи та результати
            // ============================================================

            enum class MarketErrorCode
            {
                None = 0,
                InvalidArgument,
                RiskRejected,
                NotFound,
                NotSupported,
                InternalError
            };

            struct MarketError final
            {
                MarketErrorCode code{MarketErrorCode::None};
                std::string message;
            };

            struct MarketResult final
            {
                bool ok{true};
                std::optional<MarketError> error;

                static MarketResult Ok()
                {
                    return {true, std::nullopt};
                }

                static MarketResult Fail(MarketErrorCode code, std::string msg)
                {
                    MarketResult r;
                    r.ok = false;
                    r.error = MarketError{code, std::move(msg)};
                    return r;
                }
            };

            // Повернення ідентифікаторів/об'єктів після операцій
            struct PlaceOrderResult final
            {
                bool accepted{false};
                std::optional<MarketError> error;

                // зазвичай повертають id прийнятого ордера
                std::int64_t orderId{0};

                // якщо під час постановки одразу пройшли угоди (агресивний ордер)
                std::vector<Trade> immediateTrades;

                static PlaceOrderResult Accepted(std::int64_t id)
                {
                    PlaceOrderResult r;
                    r.accepted = true;
                    r.orderId = id;
                    return r;
                }

                static PlaceOrderResult Rejected(MarketErrorCode code, std::string msg)
                {
                    PlaceOrderResult r;
                    r.accepted = false;
                    r.error = MarketError{code, std::move(msg)};
                    return r;
                }
            };

            struct CancelOrderResult final
            {
                bool cancelled{false};
                std::optional<MarketError> error;

                static CancelOrderResult Cancelled()
                {
                    CancelOrderResult r;
                    r.cancelled = true;
                    return r;
                }

                static CancelOrderResult Fail(MarketErrorCode code, std::string msg)
                {
                    CancelOrderResult r;
                    r.cancelled = false;
                    r.error = MarketError{code, std::move(msg)};
                    return r;
                }
            };

            // ============================================================
            // 2) Market Snapshot / OrderBook view models
            // ============================================================

            struct PriceLevel final
            {
                double price{0.0};
                int totalQty{0};
                std::size_t orderCount{0};
            };

            struct OrderBookView final
            {
                std::string symbol;

                // Топ рівні (агреговані)
                std::vector<PriceLevel> bids; // buy
                std::vector<PriceLevel> asks; // sell

                // Для debug/симуляції: сирі ордери (опційно)
                std::vector<Order> rawBuys;
                std::vector<Order> rawSells;
            };

            struct MarketSnapshot final
            {
                std::int64_t snapshotTs{0};

                // last traded price по символу (якщо є)
                std::unordered_map<std::string, double> lastPrice;

                // спред/кращі котирування (якщо є)
                std::unordered_map<std::string, double> bestBid;
                std::unordered_map<std::string, double> bestAsk;

                // volume (простий приклад)
                std::unordered_map<std::string, double> volumeNotional;
            };

            // ============================================================
            // 3) Query objects
            // ============================================================

            struct MarketQuery final
            {
                std::optional<std::string> symbol;
                std::optional<std::int64_t> fromTs;
                std::optional<std::int64_t> toTs;

                void Validate() const
                {
                    if (fromTs && toTs && *fromTs > *toTs)
                        throw std::invalid_argument("MarketQuery: fromTs > toTs");
                }
            };

            struct TradesQuery final
            {
                std::optional<std::string> symbol;
                std::optional<std::int64_t> fromTs;
                std::optional<std::int64_t> toTs;
                std::size_t limit{1000};

                void Validate() const
                {
                    if (fromTs && toTs && *fromTs > *toTs)
                        throw std::invalid_argument("TradesQuery: fromTs > toTs");
                    if (limit == 0)
                        throw std::invalid_argument("TradesQuery.limit must be > 0");
                    if (limit > 5'000'000u)
                        throw std::invalid_argument("TradesQuery.limit too large");
                }
            };

            // ============================================================
            // 4) Events (Observer pattern)
            // ============================================================

            enum class MarketEventType
            {
                None = 0,
                OrderAccepted,
                OrderRejected,
                OrderCancelled,
                TradeExecuted,
                SnapshotUpdated,
                SessionStarted,
                SessionEnded
            };

            struct MarketEvent final
            {
                MarketEventType type{MarketEventType::None};
                std::int64_t ts{0};

                std::optional<std::int64_t> orderId;
                std::optional<std::int64_t> tradeId;
                std::optional<std::string> symbol;

                std::string message;
            };

            using MarketEventHandler = std::function<void(const MarketEvent &)>;

            struct SubscriptionToken final
            {
                std::uint64_t value{0};
                bool operator==(const SubscriptionToken &other) const noexcept { return value == other.value; }
                bool operator!=(const SubscriptionToken &other) const noexcept { return !(*this == other); }
            };

            // ============================================================
            // 5) Simulation controls
            // ============================================================

            struct SimulationConfig final
            {
                // обмеження на кількість рівнів стакана в snapshots
                std::size_t bookDepthLevels{10};

                // максимальна кількість подій, що зберігаються
                std::size_t maxStoredEvents{10'000};

                // максимальна кількість угод, що зберігаються
                std::size_t maxStoredTrades{1'000'000};

                // якщо true — PlaceOrder може одразу матчити
                bool immediateMatching{true};

                void Validate() const
                {
                    if (bookDepthLevels == 0)
                        throw std::invalid_argument("SimulationConfig.bookDepthLevels must be > 0");
                    if (maxStoredEvents == 0)
                        throw std::invalid_argument("SimulationConfig.maxStoredEvents must be > 0");
                }
            };

            // ============================================================
            // 6) IMarketService
            // ============================================================

            class IMarketService
            {
            public:
                virtual ~IMarketService() = default;

                // --------------------------------------------------------
                // Session lifecycle
                // --------------------------------------------------------

                // Старт сесії/симуляції (очистка стану, підготовка)
                virtual MarketResult StartSession(const SimulationConfig &cfg) = 0;

                // Завершити сесію (flush, підсумки)
                virtual MarketResult EndSession() = 0;

                // Чи активна сесія
                virtual bool IsSessionActive() const = 0;

                // Поточний timestamp симуляції (якщо є clock)
                virtual std::int64_t Now() const = 0;

                // --------------------------------------------------------
                // Orders: place/cancel/get
                // --------------------------------------------------------

                // Розмістити ордер
                virtual PlaceOrderResult PlaceOrder(const Order &order) = 0;

                // Скасувати ордер по ID
                virtual CancelOrderResult CancelOrder(std::int64_t orderId, std::int64_t ts) = 0;

                // Отримати ордер по ID (якщо сервіс тримає кеш/стан)
                virtual std::optional<Order> GetOrderById(std::int64_t orderId) const = 0;

                // Активні ордери по символу (для UI/відладки)
                virtual std::vector<Order> GetActiveOrdersBySymbol(const std::string &symbol) const = 0;

                // Активні ордери трейдера (опційно)
                virtual std::vector<Order> GetActiveOrdersByTrader(int traderId) const
                {
                    (void)traderId;
                    throw std::logic_error("GetActiveOrdersByTrader: not supported");
                }

                // --------------------------------------------------------
                // Trades: access/history
                // --------------------------------------------------------

                // Отримати всі trades (може бути багато)
                virtual std::vector<Trade> GetAllTrades() const = 0;

                // Пошук trades за параметрами (опційно)
                virtual std::vector<Trade> QueryTrades(const TradesQuery &q) const
                {
                    (void)q;
                    throw std::logic_error("QueryTrades: not supported");
                }

                // Отримати trade по ID (опційно)
                virtual std::optional<Trade> GetTradeById(std::int64_t tradeId) const
                {
                    (void)tradeId;
                    throw std::logic_error("GetTradeById: not supported");
                }

                // --------------------------------------------------------
                // Market data: snapshots / order book
                // --------------------------------------------------------

                // Знімок ринку (last/best/volume)
                virtual MarketSnapshot GetSnapshot() const = 0;

                // Стакан по символу (агрегований)
                virtual OrderBookView GetOrderBook(const std::string &symbol,
                                                   std::size_t depthLevels) const = 0;

                // Спрощена версія
                virtual OrderBookView GetOrderBook(const std::string &symbol) const
                {
                    return GetOrderBook(symbol, 10);
                }

                // Остання ціна по символу (nullopt якщо немає trades)
                virtual std::optional<double> LastPrice(const std::string &symbol) const = 0;

                // Best bid/ask (nullopt якщо немає)
                virtual std::optional<double> BestBid(const std::string &symbol) const = 0;
                virtual std::optional<double> BestAsk(const std::string &symbol) const = 0;

                // --------------------------------------------------------
                // Simulation step control (optional)
                // --------------------------------------------------------

                // Один "крок" симуляції (наприклад, стратегія->ордери->матчінг->снапшот)
                virtual MarketResult Step(std::int64_t ts) = 0;

                // Запустити N кроків (дефолтна реалізація через Step)
                virtual MarketResult RunSteps(std::int64_t startTs, std::int64_t endTs)
                {
                    if (startTs <= 0 || endTs <= 0)
                        return MarketResult::Fail(MarketErrorCode::InvalidArgument, "RunSteps: timestamps must be > 0");
                    if (startTs > endTs)
                        return MarketResult::Fail(MarketErrorCode::InvalidArgument, "RunSteps: startTs > endTs");

                    for (std::int64_t ts = startTs; ts <= endTs; ++ts)
                    {
                        auto r = Step(ts);
                        if (!r.ok)
                            return r;
                    }
                    return MarketResult::Ok();
                }

                // --------------------------------------------------------
                // Events subscription
                // --------------------------------------------------------

                // Підписка на ринкові події (Observer)
                virtual SubscriptionToken Subscribe(MarketEventHandler handler) = 0;

                // Відписка
                virtual MarketResult Unsubscribe(SubscriptionToken token) = 0;

                // Отримати останні події (для UI/debug)
                virtual std::vector<MarketEvent> GetRecentEvents(std::size_t limit = 1000) const = 0;

                // --------------------------------------------------------
                // Maintenance / reset
                // --------------------------------------------------------

                // Повна очистка стану біржі (ордери/угоди/події)
                virtual MarketResult Reset() = 0;

                // Очистити лише події
                virtual MarketResult ClearEvents() = 0;

                // --------------------------------------------------------
                // Optional: configuration
                // --------------------------------------------------------

                virtual SimulationConfig GetConfig() const
                {
                    throw std::logic_error("GetConfig: not supported");
                }

                virtual MarketResult UpdateConfig(const SimulationConfig &cfg)
                {
                    (void)cfg;
                    return MarketResult::Fail(MarketErrorCode::NotSupported, "UpdateConfig not supported");
                }

                // --------------------------------------------------------
                // Optional: health / diagnostics
                // --------------------------------------------------------

                virtual bool ValidateIntegrity() const
                {
                    // default: unknown, assume ok
                    return true;
                }

                virtual std::optional<MarketError> LastError() const
                {
                    return std::nullopt;
                }
            };

        } // namespace Services
    } // namespace Interfaces
} // namespace TradeSphere
