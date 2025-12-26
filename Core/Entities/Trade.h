#pragma once

#include <string>
#include <cstdint>
#include <stdexcept>
#include <ostream>

#include "../../Core/Enums/TradeStatus.h"

namespace TradeSphere
{
    namespace Core
    {
        namespace Entities
        {

            class Trade
            {
            public:
                // -----------------------------------------------------
                // Конструктори
                // -----------------------------------------------------
                Trade() = default;

                Trade(std::int64_t id,
                      std::int64_t buyOrderId,
                      std::int64_t sellOrderId,
                      std::string symbol,
                      double price,
                      int quantity,
                      std::int64_t timestamp,
                      Enums::TradeStatus status = Enums::TradeStatus::Created)
                    : id_(id),
                      buyOrderId_(buyOrderId),
                      sellOrderId_(sellOrderId),
                      symbol_(std::move(symbol)),
                      price_(price),
                      quantity_(quantity),
                      timestamp_(timestamp),
                      status_(status)
                {
                    Validate();
                }

                // -----------------------------------------------------
                // Гетери
                // -----------------------------------------------------
                std::int64_t Id() const noexcept { return id_; }
                std::int64_t BuyOrderId() const noexcept { return buyOrderId_; }
                std::int64_t SellOrderId() const noexcept { return sellOrderId_; }

                const std::string &Symbol() const noexcept { return symbol_; }
                double Price() const noexcept { return price_; }
                int Quantity() const noexcept { return quantity_; }
                std::int64_t Timestamp() const noexcept { return timestamp_; }

                Enums::TradeStatus Status() const noexcept { return status_; }

                // -----------------------------------------------------
                // Стан угоди
                // -----------------------------------------------------
                bool IsActive() const noexcept
                {
                    return Enums::IsActive(status_);
                }

                bool IsFinal() const noexcept
                {
                    return Enums::IsFinal(status_);
                }

                bool IsExecutable() const noexcept
                {
                    return Enums::IsExecutable(status_);
                }

                bool IsFilled() const noexcept
                {
                    return status_ == Enums::TradeStatus::Filled ||
                           status_ == Enums::TradeStatus::Settled;
                }

                // -----------------------------------------------------
                // Бізнес-обчислення
                // -----------------------------------------------------
                double Notional() const noexcept
                {
                    return price_ * static_cast<double>(quantity_);
                }

                // Простий placeholder для комісій (можна замінити сервісом FeePolicy)
                double EstimatedFee(double rate) const
                {
                    if (rate < 0.0)
                        throw std::invalid_argument("Fee rate must be non-negative");
                    return Notional() * rate;
                }

                // -----------------------------------------------------
                // Валідація
                // -----------------------------------------------------
                void Validate() const
                {
                    if (id_ <= 0)
                        throw std::logic_error("Trade id must be positive");

                    if (buyOrderId_ <= 0)
                        throw std::logic_error("Buy order id must be positive");

                    if (sellOrderId_ <= 0)
                        throw std::logic_error("Sell order id must be positive");

                    if (buyOrderId_ == sellOrderId_)
                        throw std::logic_error("Buy/Sell order ids must be different");

                    if (symbol_.empty())
                        throw std::logic_error("Trade symbol must not be empty");

                    if (price_ <= 0.0)
                        throw std::logic_error("Trade price must be positive");

                    if (quantity_ <= 0)
                        throw std::logic_error("Trade quantity must be positive");

                    if (timestamp_ <= 0)
                        throw std::logic_error("Trade timestamp must be positive");

                    Enums::Validate(status_);
                }

                // -----------------------------------------------------
                // State machine: зміна статусу
                // -----------------------------------------------------
                void SetStatus(Enums::TradeStatus newStatus)
                {
                    Enums::Validate(newStatus);

                    if (status_ == newStatus)
                        return; // no-op

                    if (!Enums::CanTransition(status_, newStatus))
                    {
                        throw std::logic_error(
                            "Invalid trade status transition: " +
                            Enums::ToString(status_) + " -> " +
                            Enums::ToString(newStatus));
                    }

                    status_ = newStatus;
                }

                // Типові переходи (зручні методи)
                void MarkOpen()
                {
                    SetStatus(Enums::TradeStatus::Open);
                }

                void MarkPartiallyFilled()
                {
                    SetStatus(Enums::TradeStatus::PartiallyFilled);
                }

                void MarkFilled()
                {
                    SetStatus(Enums::TradeStatus::Filled);
                }

                void MarkCancelled()
                {
                    // Дозволено лише з Open/PartiallyFilled
                    SetStatus(Enums::TradeStatus::Cancelled);
                }

                void MarkRejected()
                {
                    // Дозволено лише з Created
                    SetStatus(Enums::TradeStatus::Rejected);
                }

                void MarkSettled()
                {
                    SetStatus(Enums::TradeStatus::Settled);
                }

                // -----------------------------------------------------
                // Зміна параметрів (обмежено)
                // -----------------------------------------------------
                // У доменній моделі часто після створення угоди параметри не змінюють.
                // Але для симуляцій інколи дозволяють коригувати qty (наприклад, partial).
                void ReduceQuantity(int executedQty)
                {
                    if (executedQty <= 0)
                        throw std::invalid_argument("Executed quantity must be positive");

                    if (executedQty > quantity_)
                        throw std::logic_error("Executed quantity exceeds trade quantity");

                    // Якщо зменшили — це фактично часткове виконання в контексті симуляції.
                    quantity_ -= executedQty;

                    if (quantity_ == 0)
                    {
                        // Тут ми не можемо автоматично ставити Filled, бо залежить від політики.
                        // Але для простоти можна зробити:
                        // SetStatus(Enums::TradeStatus::Filled);
                    }
                }

                // -----------------------------------------------------
                // Вивід у потік
                // -----------------------------------------------------
                friend std::ostream &operator<<(std::ostream &os, const Trade &t)
                {
                    os << "Trade["
                       << "id=" << t.id_
                       << ", symbol=" << t.symbol_
                       << ", qty=" << t.quantity_
                       << ", price=" << t.price_
                       << ", buy=" << t.buyOrderId_
                       << ", sell=" << t.sellOrderId_
                       << ", status=" << Enums::ToUpperString(t.status_)
                       << "]";
                    return os;
                }

                // -----------------------------------------------------
                // Порівняння (для сортування по часу/ID)
                // -----------------------------------------------------
                bool operator<(const Trade &other) const noexcept
                {
                    if (timestamp_ != other.timestamp_)
                        return timestamp_ < other.timestamp_;
                    return id_ < other.id_;
                }

            private:
                // -----------------------------------------------------
                // Поля
                // -----------------------------------------------------
                std::int64_t id_{0};
                std::int64_t buyOrderId_{0};
                std::int64_t sellOrderId_{0};

                std::string symbol_;
                double price_{0.0};
                int quantity_{0};

                std::int64_t timestamp_{0};
                Enums::TradeStatus status_{Enums::TradeStatus::Created};
            };

        } // namespace Entities
    } // namespace Core
} // namespace TradeSphere
