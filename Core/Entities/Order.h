#pragma once

#include <string>
#include <cstdint>
#include <stdexcept>
#include <ostream>

#include "../../Core/Enums/OrderSide.h"
#include "../../Core/Enums/OrderType.h"

namespace TradeSphere
{
    namespace Core
    {
        namespace Entities
        {

            class Order
            {
            public:
                // -----------------------------------------------------
                // Конструктори
                // -----------------------------------------------------
                Order() = default;

                Order(std::int64_t id,
                      int traderId,
                      std::string symbol,
                      Enums::OrderSide side,
                      Enums::OrderType type,
                      double price,
                      int quantity,
                      std::int64_t timestamp)
                    : id_(id),
                      traderId_(traderId),
                      symbol_(std::move(symbol)),
                      side_(side),
                      type_(type),
                      price_(price),
                      quantity_(quantity),
                      remaining_(quantity),
                      timestamp_(timestamp)
                {
                    Validate();
                }

                // -----------------------------------------------------
                // Ідентифікація
                // -----------------------------------------------------
                std::int64_t Id() const noexcept { return id_; }
                int TraderId() const noexcept { return traderId_; }
                const std::string &Symbol() const noexcept { return symbol_; }

                // -----------------------------------------------------
                // Тип та сторона
                // -----------------------------------------------------
                Enums::OrderSide Side() const noexcept { return side_; }
                Enums::OrderType Type() const noexcept { return type_; }

                bool IsBuy() const noexcept { return Enums::IsBuy(side_); }
                bool IsSell() const noexcept { return Enums::IsSell(side_); }

                // -----------------------------------------------------
                // Ціна та кількість
                // -----------------------------------------------------
                double Price() const noexcept { return price_; }
                int Quantity() const noexcept { return quantity_; }
                int Remaining() const noexcept { return remaining_; }

                bool IsFilled() const noexcept { return remaining_ == 0; }
                bool IsPartiallyFilled() const noexcept
                {
                    return remaining_ < quantity_ && remaining_ > 0;
                }

                // -----------------------------------------------------
                // Час
                // -----------------------------------------------------
                std::int64_t Timestamp() const noexcept { return timestamp_; }

                // -----------------------------------------------------
                // Бізнес-логіка стану
                // -----------------------------------------------------
                bool IsMarket() const noexcept
                {
                    return Enums::IsMarket(type_);
                }

                bool IsLimit() const noexcept
                {
                    return Enums::IsLimit(type_);
                }

                bool IsExecutable() const noexcept
                {
                    return remaining_ > 0;
                }

                // -----------------------------------------------------
                // Зменшення залишку (після трейду)
                // -----------------------------------------------------
                void Reduce(int executedQty)
                {
                    if (executedQty <= 0)
                        throw std::invalid_argument("Executed quantity must be positive");

                    if (executedQty > remaining_)
                        throw std::logic_error("Executed quantity exceeds remaining");

                    remaining_ -= executedQty;
                }

                // -----------------------------------------------------
                // Ринкова перевірка ціни
                // -----------------------------------------------------
                bool MatchesPrice(double marketPrice) const noexcept
                {
                    if (IsBuy())
                        return price_ >= marketPrice;
                    return price_ <= marketPrice;
                }

                // -----------------------------------------------------
                // Повна вартість ордера
                // -----------------------------------------------------
                double Notional() const noexcept
                {
                    return price_ * static_cast<double>(quantity_);
                }

                double RemainingNotional() const noexcept
                {
                    return price_ * static_cast<double>(remaining_);
                }

                // -----------------------------------------------------
                // Валідація ордера
                // -----------------------------------------------------
                void Validate() const
                {
                    if (id_ <= 0)
                        throw std::logic_error("Order id must be positive");

                    if (traderId_ <= 0)
                        throw std::logic_error("Trader id must be positive");

                    if (symbol_.empty())
                        throw std::logic_error("Order symbol must not be empty");

                    Enums::Validate(side_);
                    Enums::Validate(type_);

                    if (quantity_ <= 0)
                        throw std::logic_error("Order quantity must be positive");

                    if (Enums::RequiresPrice(type_) && price_ <= 0.0)
                        throw std::logic_error("Order price must be positive");

                    if (timestamp_ <= 0)
                        throw std::logic_error("Timestamp must be positive");
                }

                // -----------------------------------------------------
                // Порівняння для order book
                // -----------------------------------------------------
                bool operator<(const Order &other) const noexcept
                {
                    // Buy: вища ціна — більший пріоритет
                    // Sell: нижча ціна — більший пріоритет
                    if (side_ == other.side_)
                    {
                        if (side_ == Enums::OrderSide::Buy)
                            return price_ > other.price_;
                        return price_ < other.price_;
                    }
                    return timestamp_ < other.timestamp_;
                }

                // -----------------------------------------------------
                // Вивід у потік
                // -----------------------------------------------------
                friend std::ostream &operator<<(std::ostream &os, const Order &o)
                {
                    os << "Order["
                       << "id=" << o.id_
                       << ", trader=" << o.traderId_
                       << ", symbol=" << o.symbol_
                       << ", side=" << Enums::ToUpperString(o.side_)
                       << ", type=" << Enums::ToUpperString(o.type_)
                       << ", price=" << o.price_
                       << ", qty=" << o.quantity_
                       << ", remaining=" << o.remaining_
                       << "]";
                    return os;
                }

            private:
                // -----------------------------------------------------
                // Поля (інкапсульовані)
                // -----------------------------------------------------
                std::int64_t id_{0};
                int traderId_{0};
                std::string symbol_;

                Enums::OrderSide side_{Enums::OrderSide::Buy};
                Enums::OrderType type_{Enums::OrderType::Limit};

                double price_{0.0};
                int quantity_{0};
                int remaining_{0};

                std::int64_t timestamp_{0};
            };

        } // namespace Entities
    } // namespace Core
} // namespace TradeSphere
