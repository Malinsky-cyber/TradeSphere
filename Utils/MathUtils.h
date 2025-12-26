#pragma once

#include <cmath>
#include <limits>
#include <cstdint>
#include <algorithm>
#include <stdexcept>
#include <type_traits>

namespace TradeSphere
{
    namespace Utils
    {

        // ============================================================
        // Constants
        // ============================================================
        constexpr double EPSILON = 1e-9;

        // ============================================================
        // Basic numeric checks
        // ============================================================
        inline bool IsFinite(double v) noexcept
        {
            return std::isfinite(v);
        }

        inline bool IsPositive(double v) noexcept
        {
            return IsFinite(v) && v > 0.0;
        }

        inline bool IsNonNegative(double v) noexcept
        {
            return IsFinite(v) && v >= 0.0;
        }

        inline bool AlmostEqual(double a, double b, double eps = EPSILON) noexcept
        {
            return std::fabs(a - b) <= eps;
        }

        // ============================================================
        // Safe comparisons
        // ============================================================
        inline bool LessOrEqual(double a, double b, double eps = EPSILON) noexcept
        {
            return a < b || AlmostEqual(a, b, eps);
        }

        inline bool GreaterOrEqual(double a, double b, double eps = EPSILON) noexcept
        {
            return a > b || AlmostEqual(a, b, eps);
        }

        // ============================================================
        // Rounding helpers
        // ============================================================
        inline double Round(double value, int decimals)
        {
            if (decimals < 0)
                throw std::invalid_argument("Round: decimals < 0");

            const double factor = std::pow(10.0, decimals);
            return std::round(value * factor) / factor;
        }

        inline double FloorToStep(double value, double step)
        {
            if (step <= 0.0)
                throw std::invalid_argument("FloorToStep: step <= 0");

            return std::floor(value / step) * step;
        }

        inline double CeilToStep(double value, double step)
        {
            if (step <= 0.0)
                throw std::invalid_argument("CeilToStep: step <= 0");

            return std::ceil(value / step) * step;
        }

        // ============================================================
        // Clamp
        // ============================================================
        template <typename T>
        inline T Clamp(T value, T minVal, T maxVal)
        {
            static_assert(std::is_arithmetic<T>::value,
                          "Clamp requires arithmetic type");

            if (minVal > maxVal)
                throw std::logic_error("Clamp: minVal > maxVal");

            return std::max(minVal, std::min(value, maxVal));
        }

        // ============================================================
        // Percentage helpers
        // ============================================================
        inline double Percent(double value, double percent)
        {
            return value * percent / 100.0;
        }

        inline double PercentChange(double from, double to)
        {
            if (AlmostEqual(from, 0.0))
                throw std::logic_error("PercentChange: division by zero");

            return (to - from) / from * 100.0;
        }

        // ============================================================
        // Risk / trading helpers
        // ============================================================
        inline double Notional(double price, int quantity)
        {
            if (price <= 0.0)
                throw std::logic_error("Notional: price <= 0");

            if (quantity <= 0)
                throw std::logic_error("Notional: quantity <= 0");

            return price * static_cast<double>(quantity);
        }

        inline double SafeDivide(double numerator, double denominator)
        {
            if (AlmostEqual(denominator, 0.0))
                throw std::logic_error("SafeDivide: denominator is zero");

            return numerator / denominator;
        }

        // ============================================================
        // Moving averages
        // ============================================================
        template <typename Iter>
        inline double SimpleMovingAverage(Iter begin, Iter end)
        {
            if (begin == end)
                throw std::logic_error("SMA: empty range");

            double sum = 0.0;
            std::size_t count = 0;

            for (auto it = begin; it != end; ++it)
            {
                sum += static_cast<double>(*it);
                ++count;
            }

            return sum / static_cast<double>(count);
        }

        // ============================================================
        // VWAP helper
        // ============================================================
        template <typename PriceIter, typename VolumeIter>
        inline double VWAP(
            PriceIter priceBegin,
            PriceIter priceEnd,
            VolumeIter volumeBegin)
        {
            double weightedSum = 0.0;
            double volumeSum = 0.0;

            for (; priceBegin != priceEnd; ++priceBegin, ++volumeBegin)
            {
                const double price = static_cast<double>(*priceBegin);
                const double volume = static_cast<double>(*volumeBegin);

                if (price <= 0.0 || volume <= 0.0)
                    continue;

                weightedSum += price * volume;
                volumeSum += volume;
            }

            if (AlmostEqual(volumeSum, 0.0))
                throw std::logic_error("VWAP: total volume is zero");

            return weightedSum / volumeSum;
        }

        // ============================================================
        // Integer helpers
        // ============================================================
        inline bool IsEven(std::int64_t v) noexcept
        {
            return (v % 2) == 0;
        }

        inline bool IsOdd(std::int64_t v) noexcept
        {
            return (v % 2) != 0;
        }

    } // namespace Utils
} // namespace TradeSphere
