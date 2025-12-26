#pragma once

#include <chrono>
#include <cstdint>
#include <string>
#include <sstream>
#include <iomanip>
#include <stdexcept>

namespace TradeSphere
{
    namespace Utils
    {

        // ============================================================
        // Aliases
        // ============================================================
        using Clock = std::chrono::system_clock;
        using TimePoint = Clock::time_point;

        // ============================================================
        // Now / timestamps
        // ============================================================
        inline std::int64_t NowUnixSeconds()
        {
            return std::chrono::duration_cast<std::chrono::seconds>(
                       Clock::now().time_since_epoch())
                .count();
        }

        inline std::int64_t NowUnixMillis()
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(
                       Clock::now().time_since_epoch())
                .count();
        }

        inline std::int64_t NowUnixMicros()
        {
            return std::chrono::duration_cast<std::chrono::microseconds>(
                       Clock::now().time_since_epoch())
                .count();
        }

        // ============================================================
        // Conversions
        // ============================================================
        inline TimePoint FromUnixSeconds(std::int64_t seconds)
        {
            if (seconds <= 0)
                throw std::invalid_argument("FromUnixSeconds: seconds <= 0");

            return TimePoint{std::chrono::seconds(seconds)};
        }

        inline TimePoint FromUnixMillis(std::int64_t millis)
        {
            if (millis <= 0)
                throw std::invalid_argument("FromUnixMillis: millis <= 0");

            return TimePoint{std::chrono::milliseconds(millis)};
        }

        inline std::int64_t ToUnixSeconds(const TimePoint &tp)
        {
            return std::chrono::duration_cast<std::chrono::seconds>(
                       tp.time_since_epoch())
                .count();
        }

        inline std::int64_t ToUnixMillis(const TimePoint &tp)
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(
                       tp.time_since_epoch())
                .count();
        }

        // ============================================================
        // Time arithmetic
        // ============================================================
        inline TimePoint AddSeconds(const TimePoint &tp, std::int64_t seconds)
        {
            return tp + std::chrono::seconds(seconds);
        }

        inline TimePoint AddMillis(const TimePoint &tp, std::int64_t millis)
        {
            return tp + std::chrono::milliseconds(millis);
        }

        inline std::int64_t DiffSeconds(const TimePoint &a, const TimePoint &b)
        {
            return std::chrono::duration_cast<std::chrono::seconds>(b - a).count();
        }

        inline std::int64_t DiffMillis(const TimePoint &a, const TimePoint &b)
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(b - a).count();
        }

        // ============================================================
        // Formatting helpers
        // ============================================================
        inline std::string ToIsoString(const TimePoint &tp)
        {
            std::time_t t = Clock::to_time_t(tp);
            std::tm tm{};

#if defined(_WIN32)
            gmtime_s(&tm, &t);
#else
            gmtime_r(&t, &tm);
#endif

            std::ostringstream oss;
            oss << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
            return oss.str();
        }

        inline std::string ToReadableString(const TimePoint &tp)
        {
            std::time_t t = Clock::to_time_t(tp);
            std::tm tm{};

#if defined(_WIN32)
            localtime_s(&tm, &t);
#else
            localtime_r(&t, &tm);
#endif

            std::ostringstream oss;
            oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
            return oss.str();
        }

        // ============================================================
        // Parsing (basic)
        // ============================================================
        // Очікує формат: YYYY-MM-DD HH:MM:SS (local time)
        inline TimePoint ParseReadable(const std::string &value)
        {
            std::tm tm{};
            std::istringstream iss(value);
            iss >> std::get_time(&tm, "%Y-%m-%d %H:%M:%S");

            if (iss.fail())
                throw std::logic_error("ParseReadable: invalid format");

#if defined(_WIN32)
            std::time_t t = _mkgmtime(&tm);
#else
            std::time_t t = timegm(&tm);
#endif

            return Clock::from_time_t(t);
        }

        // ============================================================
        // Validation helpers
        // ============================================================
        inline bool IsValidUnixSeconds(std::int64_t ts) noexcept
        {
            return ts > 0;
        }

        inline bool IsValidUnixMillis(std::int64_t ts) noexcept
        {
            return ts > 0;
        }

        // ============================================================
        // Trading helpers
        // ============================================================
        inline bool IsExpired(std::int64_t timestampSeconds,
                              std::int64_t ttlSeconds,
                              std::int64_t nowSeconds = NowUnixSeconds())
        {
            if (ttlSeconds <= 0)
                return false;

            return (nowSeconds - timestampSeconds) >= ttlSeconds;
        }

        inline bool IsSameDay(const TimePoint &a, const TimePoint &b)
        {
            std::time_t ta = Clock::to_time_t(a);
            std::time_t tb = Clock::to_time_t(b);

            std::tm tma{};
            std::tm tmb{};

#if defined(_WIN32)
            localtime_s(&tma, &ta);
            localtime_s(&tmb, &tb);
#else
            localtime_r(&ta, &tma);
            localtime_r(&tb, &tmb);
#endif

            return (tma.tm_year == tmb.tm_year) &&
                   (tma.tm_yday == tmb.tm_yday);
        }

    } // namespace Utils
} // namespace TradeSphere
