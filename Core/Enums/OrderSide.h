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
            // Основне enum-перелічення
            // ---------------------------------------------------------
            enum class OrderSide
            {
                Buy = 0,
                Sell = 1
            };

            // ---------------------------------------------------------
            // Масив усіх можливих значень (зручно для ітерацій)
            // ---------------------------------------------------------
            constexpr std::array<OrderSide, 2> AllOrderSides = {
                OrderSide::Buy,
                OrderSide::Sell};

            // ---------------------------------------------------------
            // Перевірка валідності
            // ---------------------------------------------------------
            constexpr bool IsValid(OrderSide side) noexcept
            {
                return side == OrderSide::Buy || side == OrderSide::Sell;
            }

            // ---------------------------------------------------------
            // Перетворення у рядок (lowercase)
            // ---------------------------------------------------------
            inline std::string ToString(OrderSide side)
            {
                switch (side)
                {
                case OrderSide::Buy:
                    return "buy";
                case OrderSide::Sell:
                    return "sell";
                default:
                    return "unknown";
                }
            }

            // ---------------------------------------------------------
            // Перетворення у рядок (uppercase)
            // ---------------------------------------------------------
            inline std::string ToUpperString(OrderSide side)
            {
                switch (side)
                {
                case OrderSide::Buy:
                    return "BUY";
                case OrderSide::Sell:
                    return "SELL";
                default:
                    return "UNKNOWN";
                }
            }

            // ---------------------------------------------------------
            // Парсинг з рядка
            // ---------------------------------------------------------
            inline OrderSide FromString(const std::string &value)
            {
                std::string v = value;
                std::transform(v.begin(), v.end(), v.begin(), ::tolower);

                if (v == "buy")
                    return OrderSide::Buy;
                if (v == "sell")
                    return OrderSide::Sell;

                throw std::invalid_argument(
                    "OrderSide::FromString - invalid value: " + value);
            }

            // ---------------------------------------------------------
            // Інверсія сторони (Buy -> Sell, Sell -> Buy)
            // ---------------------------------------------------------
            constexpr OrderSide Invert(OrderSide side)
            {
                return (side == OrderSide::Buy)
                           ? OrderSide::Sell
                           : OrderSide::Buy;
            }

            // ---------------------------------------------------------
            // Перевірка типу
            // ---------------------------------------------------------
            constexpr bool IsBuy(OrderSide side) noexcept
            {
                return side == OrderSide::Buy;
            }

            constexpr bool IsSell(OrderSide side) noexcept
            {
                return side == OrderSide::Sell;
            }

            // ---------------------------------------------------------
            // Коефіцієнт впливу на баланс
            // Buy  -> -1 (витрата коштів)
            // Sell -> +1 (надходження коштів)
            // ---------------------------------------------------------
            constexpr int BalanceSign(OrderSide side) noexcept
            {
                return (side == OrderSide::Buy) ? -1 : 1;
            }

            // ---------------------------------------------------------
            // Коефіцієнт впливу на активи
            // Buy  -> +1 (активи зростають)
            // Sell -> -1 (активи зменшуються)
            // ---------------------------------------------------------
            constexpr int AssetSign(OrderSide side) noexcept
            {
                return (side == OrderSide::Buy) ? 1 : -1;
            }

            // ---------------------------------------------------------
            // Вивід у потік (std::cout << OrderSide)
            // ---------------------------------------------------------
            inline std::ostream &operator<<(std::ostream &os, OrderSide side)
            {
                os << ToUpperString(side);
                return os;
            }

            // ---------------------------------------------------------
            // Порівняння (зручність для сортувань)
            // Buy < Sell
            // ---------------------------------------------------------
            constexpr bool operator<(OrderSide a, OrderSide b) noexcept
            {
                return static_cast<int>(a) < static_cast<int>(b);
            }

            // ---------------------------------------------------------
            // Строге порівняння
            // ---------------------------------------------------------
            constexpr bool operator==(OrderSide a, OrderSide b) noexcept
            {
                return static_cast<int>(a) == static_cast<int>(b);
            }

            constexpr bool operator!=(OrderSide a, OrderSide b) noexcept
            {
                return !(a == b);
            }

            // ---------------------------------------------------------
            // Безпечна перевірка перед використанням
            // ---------------------------------------------------------
            inline void Validate(OrderSide side)
            {
                if (!IsValid(side))
                {
                    throw std::logic_error("Invalid OrderSide detected");
                }
            }

            // ---------------------------------------------------------
            // Документаційний helper
            // ---------------------------------------------------------
            inline const char *Description(OrderSide side)
            {
                switch (side)
                {
                case OrderSide::Buy:
                    return "Buy order: trader wants to purchase an asset";
                case OrderSide::Sell:
                    return "Sell order: trader wants to sell an asset";
                default:
                    return "Unknown order side";
                }
            }

        } // namespace Enums
    } // namespace Core
} // namespace TradeSphere
