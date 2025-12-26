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
            // Типи ордерів
            // ---------------------------------------------------------
            enum class OrderType
            {
                Market = 0,   // Ринковий ордер
                Limit = 1,    // Лімітний ордер
                Stop = 2,     // Stop-ордер
                StopLimit = 3 // Stop-Limit ордер
            };

            // ---------------------------------------------------------
            // Усі доступні типи ордерів
            // ---------------------------------------------------------
            constexpr std::array<OrderType, 4> AllOrderTypes = {
                OrderType::Market,
                OrderType::Limit,
                OrderType::Stop,
                OrderType::StopLimit};

            // ---------------------------------------------------------
            // Перевірка валідності
            // ---------------------------------------------------------
            constexpr bool IsValid(OrderType type) noexcept
            {
                return type == OrderType::Market ||
                       type == OrderType::Limit ||
                       type == OrderType::Stop ||
                       type == OrderType::StopLimit;
            }

            // ---------------------------------------------------------
            // Перевірки конкретних типів
            // ---------------------------------------------------------
            constexpr bool IsMarket(OrderType type) noexcept
            {
                return type == OrderType::Market;
            }

            constexpr bool IsLimit(OrderType type) noexcept
            {
                return type == OrderType::Limit;
            }

            constexpr bool IsStop(OrderType type) noexcept
            {
                return type == OrderType::Stop;
            }

            constexpr bool IsStopLimit(OrderType type) noexcept
            {
                return type == OrderType::StopLimit;
            }

            // ---------------------------------------------------------
            // Перетворення у lowercase string
            // ---------------------------------------------------------
            inline std::string ToString(OrderType type)
            {
                switch (type)
                {
                case OrderType::Market:
                    return "market";
                case OrderType::Limit:
                    return "limit";
                case OrderType::Stop:
                    return "stop";
                case OrderType::StopLimit:
                    return "stop_limit";
                default:
                    return "unknown";
                }
            }

            // ---------------------------------------------------------
            // Перетворення у uppercase string
            // ---------------------------------------------------------
            inline std::string ToUpperString(OrderType type)
            {
                switch (type)
                {
                case OrderType::Market:
                    return "MARKET";
                case OrderType::Limit:
                    return "LIMIT";
                case OrderType::Stop:
                    return "STOP";
                case OrderType::StopLimit:
                    return "STOP_LIMIT";
                default:
                    return "UNKNOWN";
                }
            }

            // ---------------------------------------------------------
            // Парсинг з рядка
            // ---------------------------------------------------------
            inline OrderType OrderTypeFromString(const std::string &value)
            {
                std::string v = value;
                std::transform(v.begin(), v.end(), v.begin(), ::tolower);

                if (v == "market")
                    return OrderType::Market;
                if (v == "limit")
                    return OrderType::Limit;
                if (v == "stop")
                    return OrderType::Stop;
                if (v == "stop_limit" || v == "stoplimit")
                    return OrderType::StopLimit;

                throw std::invalid_argument(
                    "OrderType::FromString - invalid value: " + value);
            }

            // ---------------------------------------------------------
            // Чи потребує ордер ціни
            // ---------------------------------------------------------
            constexpr bool RequiresPrice(OrderType type) noexcept
            {
                return type == OrderType::Limit ||
                       type == OrderType::Stop ||
                       type == OrderType::StopLimit;
            }

            // ---------------------------------------------------------
            // Чи виконується ордер миттєво
            // ---------------------------------------------------------
            constexpr bool IsImmediate(OrderType type) noexcept
            {
                return type == OrderType::Market;
            }

            // ---------------------------------------------------------
            // Чи зберігається в OrderBook
            // ---------------------------------------------------------
            constexpr bool IsPersistent(OrderType type) noexcept
            {
                return type != OrderType::Market;
            }

            // ---------------------------------------------------------
            // Чи може бути відкладеним
            // ---------------------------------------------------------
            constexpr bool IsConditional(OrderType type) noexcept
            {
                return type == OrderType::Stop ||
                       type == OrderType::StopLimit;
            }

            // ---------------------------------------------------------
            // Порівняння пріоритету виконання
            // Market > Limit > Stop > StopLimit
            // ---------------------------------------------------------
            constexpr int Priority(OrderType type) noexcept
            {
                switch (type)
                {
                case OrderType::Market:
                    return 4;
                case OrderType::Limit:
                    return 3;
                case OrderType::Stop:
                    return 2;
                case OrderType::StopLimit:
                    return 1;
                default:
                    return 0;
                }
            }

            // ---------------------------------------------------------
            // Оператор виводу у потік
            // ---------------------------------------------------------
            inline std::ostream &operator<<(std::ostream &os, OrderType type)
            {
                os << ToUpperString(type);
                return os;
            }

            // ---------------------------------------------------------
            // Порівняння для сортувань
            // ---------------------------------------------------------
            constexpr bool operator<(OrderType a, OrderType b) noexcept
            {
                return Priority(a) < Priority(b);
            }

            constexpr bool operator==(OrderType a, OrderType b) noexcept
            {
                return static_cast<int>(a) == static_cast<int>(b);
            }

            constexpr bool operator!=(OrderType a, OrderType b) noexcept
            {
                return !(a == b);
            }

            // ---------------------------------------------------------
            // Валідація перед використанням
            // ---------------------------------------------------------
            inline void Validate(OrderType type)
            {
                if (!IsValid(type))
                {
                    throw std::logic_error("Invalid OrderType detected");
                }
            }

            // ---------------------------------------------------------
            // Опис типу ордера
            // ---------------------------------------------------------
            inline const char *Description(OrderType type)
            {
                switch (type)
                {
                case OrderType::Market:
                    return "Market order: executed immediately at best price";
                case OrderType::Limit:
                    return "Limit order: executed at specified price or better";
                case OrderType::Stop:
                    return "Stop order: activated when stop price is reached";
                case OrderType::StopLimit:
                    return "Stop-Limit order: combines stop and limit behavior";
                default:
                    return "Unknown order type";
                }
            }

        } // namespace Enums
    } // namespace Core
} // namespace TradeSphere
