#pragma once

#include <string>
#include <stdexcept>
#include <ostream>
#include <algorithm>
#include <array>

namespace TradeSphere
{
    namespace Core
    {
        namespace Enums
        {

            // ---------------------------------------------------------
            // Статуси угоди
            // ---------------------------------------------------------
            enum class TradeStatus
            {
                Created = 0,         // Створена, але не виконана
                Open = 1,            // Активна (очікує виконання)
                PartiallyFilled = 2, // Частково виконана
                Filled = 3,          // Повністю виконана
                Cancelled = 4,       // Скасована
                Rejected = 5,        // Відхилена (risk / validation)
                Settled = 6          // Розрахована (clearing)
            };

            // ---------------------------------------------------------
            // Усі можливі статуси
            // ---------------------------------------------------------
            constexpr std::array<TradeStatus, 7> AllTradeStatuses = {
                TradeStatus::Created,
                TradeStatus::Open,
                TradeStatus::PartiallyFilled,
                TradeStatus::Filled,
                TradeStatus::Cancelled,
                TradeStatus::Rejected,
                TradeStatus::Settled};

            // ---------------------------------------------------------
            // Перевірка валідності
            // ---------------------------------------------------------
            constexpr bool IsValid(TradeStatus status) noexcept
            {
                return status == TradeStatus::Created ||
                       status == TradeStatus::Open ||
                       status == TradeStatus::PartiallyFilled ||
                       status == TradeStatus::Filled ||
                       status == TradeStatus::Cancelled ||
                       status == TradeStatus::Rejected ||
                       status == TradeStatus::Settled;
            }

            // ---------------------------------------------------------
            // Перевірки станів
            // ---------------------------------------------------------
            constexpr bool IsActive(TradeStatus status) noexcept
            {
                return status == TradeStatus::Open ||
                       status == TradeStatus::PartiallyFilled;
            }

            constexpr bool IsFinal(TradeStatus status) noexcept
            {
                return status == TradeStatus::Filled ||
                       status == TradeStatus::Cancelled ||
                       status == TradeStatus::Rejected ||
                       status == TradeStatus::Settled;
            }

            constexpr bool IsExecutable(TradeStatus status) noexcept
            {
                return status == TradeStatus::Created ||
                       status == TradeStatus::Open ||
                       status == TradeStatus::PartiallyFilled;
            }

            // ---------------------------------------------------------
            // Перетворення у lowercase string
            // ---------------------------------------------------------
            inline std::string ToString(TradeStatus status)
            {
                switch (status)
                {
                case TradeStatus::Created:
                    return "created";
                case TradeStatus::Open:
                    return "open";
                case TradeStatus::PartiallyFilled:
                    return "partially_filled";
                case TradeStatus::Filled:
                    return "filled";
                case TradeStatus::Cancelled:
                    return "cancelled";
                case TradeStatus::Rejected:
                    return "rejected";
                case TradeStatus::Settled:
                    return "settled";
                default:
                    return "unknown";
                }
            }

            // ---------------------------------------------------------
            // Перетворення у uppercase string
            // ---------------------------------------------------------
            inline std::string ToUpperString(TradeStatus status)
            {
                switch (status)
                {
                case TradeStatus::Created:
                    return "CREATED";
                case TradeStatus::Open:
                    return "OPEN";
                case TradeStatus::PartiallyFilled:
                    return "PARTIALLY_FILLED";
                case TradeStatus::Filled:
                    return "FILLED";
                case TradeStatus::Cancelled:
                    return "CANCELLED";
                case TradeStatus::Rejected:
                    return "REJECTED";
                case TradeStatus::Settled:
                    return "SETTLED";
                default:
                    return "UNKNOWN";
                }
            }

            // ---------------------------------------------------------
            // Парсинг з рядка
            // ---------------------------------------------------------
            inline TradeStatus TradeStatusFromString(const std::string &value)
            {
                std::string v = value;
                std::transform(v.begin(), v.end(), v.begin(), ::tolower);

                if (v == "created")
                    return TradeStatus::Created;
                if (v == "open")
                    return TradeStatus::Open;
                if (v == "partially_filled" || v == "partial")
                    return TradeStatus::PartiallyFilled;
                if (v == "filled")
                    return TradeStatus::Filled;
                if (v == "cancelled" || v == "canceled")
                    return TradeStatus::Cancelled;
                if (v == "rejected")
                    return TradeStatus::Rejected;
                if (v == "settled")
                    return TradeStatus::Settled;

                throw std::invalid_argument(
                    "TradeStatus::FromString - invalid value: " + value);
            }

            // ---------------------------------------------------------
            // Чи дозволений перехід між статусами
            // ---------------------------------------------------------
            constexpr bool CanTransition(TradeStatus from, TradeStatus to) noexcept
            {
                if (from == TradeStatus::Created &&
                    (to == TradeStatus::Open || to == TradeStatus::Rejected))
                    return true;

                if (from == TradeStatus::Open &&
                    (to == TradeStatus::PartiallyFilled ||
                     to == TradeStatus::Filled ||
                     to == TradeStatus::Cancelled))
                    return true;

                if (from == TradeStatus::PartiallyFilled &&
                    (to == TradeStatus::Filled ||
                     to == TradeStatus::Cancelled))
                    return true;

                if (from == TradeStatus::Filled &&
                    to == TradeStatus::Settled)
                    return true;

                return false;
            }

            // ---------------------------------------------------------
            // Оператор виводу у потік
            // ---------------------------------------------------------
            inline std::ostream &operator<<(std::ostream &os, TradeStatus status)
            {
                os << ToUpperString(status);
                return os;
            }

            // ---------------------------------------------------------
            // Порівняння
            // ---------------------------------------------------------
            constexpr bool operator==(TradeStatus a, TradeStatus b) noexcept
            {
                return static_cast<int>(a) == static_cast<int>(b);
            }

            constexpr bool operator!=(TradeStatus a, TradeStatus b) noexcept
            {
                return !(a == b);
            }

            // ---------------------------------------------------------
            // Валідація
            // ---------------------------------------------------------
            inline void Validate(TradeStatus status)
            {
                if (!IsValid(status))
                {
                    throw std::logic_error("Invalid TradeStatus detected");
                }
            }

            // ---------------------------------------------------------
            // Опис статусу
            // ---------------------------------------------------------
            inline const char *Description(TradeStatus status)
            {
                switch (status)
                {
                case TradeStatus::Created:
                    return "Trade created but not yet active";
                case TradeStatus::Open:
                    return "Trade is active and can be executed";
                case TradeStatus::PartiallyFilled:
                    return "Trade partially executed";
                case TradeStatus::Filled:
                    return "Trade fully executed";
                case TradeStatus::Cancelled:
                    return "Trade cancelled by user or system";
                case TradeStatus::Rejected:
                    return "Trade rejected by risk or validation";
                case TradeStatus::Settled:
                    return "Trade settled and balances updated";
                default:
                    return "Unknown trade status";
                }
            }

        } // namespace Enums
    } // namespace Core
} // namespace TradeSphere
