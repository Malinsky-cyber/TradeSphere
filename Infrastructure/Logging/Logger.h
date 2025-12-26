#pragma once

#include <string>
#include <sstream>
#include <iostream>
#include <iomanip>
#include <mutex>
#include <chrono>
#include <ctime>
#include <atomic>

namespace TradeSphere
{
    namespace Infrastructure
    {
        namespace Logging
        {

            // ============================================================
            // LogLevel
            // ============================================================
            enum class LogLevel
            {
                Trace = 0,
                Debug,
                Info,
                Warning,
                Error,
                Critical,
                Off
            };

            // ============================================================
            // LoggerConfig
            // ============================================================
            struct LoggerConfig final
            {
                LogLevel level{LogLevel::Info};
                bool showTimestamp{true};
                bool showLevel{true};
                bool flushAlways{true};
            };

            // ============================================================
            // Logger (header-only)
            // ============================================================
            class Logger final
            {
            public:
                // --------------------------------------------------------
                // Configuration
                // --------------------------------------------------------
                static void Configure(const LoggerConfig &cfg)
                {
                    std::lock_guard<std::mutex> lock(Mutex_());
                    Config_() = cfg;
                }

                static void SetLevel(LogLevel level)
                {
                    std::lock_guard<std::mutex> lock(Mutex_());
                    Config_().level = level;
                }

                static LogLevel GetLevel()
                {
                    std::lock_guard<std::mutex> lock(Mutex_());
                    return Config_().level;
                }

                // --------------------------------------------------------
                // Core logging
                // --------------------------------------------------------
                static void Log(LogLevel level, const std::string &message)
                {
                    if (!IsAllowed_(level))
                        return;

                    std::lock_guard<std::mutex> lock(Mutex_());

                    std::ostream &out =
                        (level == LogLevel::Error || level == LogLevel::Critical)
                            ? std::cerr
                            : std::cout;

                    if (Config_().showTimestamp)
                        out << "[" << Timestamp_() << "] ";

                    if (Config_().showLevel)
                        out << "[" << ToString_(level) << "] ";

                    out << message << std::endl;

                    if (Config_().flushAlways)
                        out.flush();
                }

                // --------------------------------------------------------
                // Convenience wrappers
                // --------------------------------------------------------
                static void Trace(const std::string &msg)
                {
                    Log(LogLevel::Trace, msg);
                }

                static void Debug(const std::string &msg)
                {
                    Log(LogLevel::Debug, msg);
                }

                static void Info(const std::string &msg)
                {
                    Log(LogLevel::Info, msg);
                }

                static void Warning(const std::string &msg)
                {
                    Log(LogLevel::Warning, msg);
                }

                static void Error(const std::string &msg)
                {
                    Log(LogLevel::Error, msg);
                }

                static void Critical(const std::string &msg)
                {
                    Log(LogLevel::Critical, msg);
                }

                // --------------------------------------------------------
                // Utility helpers
                // --------------------------------------------------------
                static bool IsEnabled(LogLevel level)
                {
                    return IsAllowed_(level);
                }

                static void Disable()
                {
                    std::lock_guard<std::mutex> lock(Mutex_());
                    Config_().level = LogLevel::Off;
                }

                // Забороняємо створення об'єктів
                Logger() = delete;

            private:
                // --------------------------------------------------------
                // Internal helpers
                // --------------------------------------------------------
                static std::string Timestamp_()
                {
                    using namespace std::chrono;

                    auto now = system_clock::now();
                    auto tt = system_clock::to_time_t(now);

                    std::tm tm{};
#if defined(_WIN32)
                    localtime_s(&tm, &tt);
#else
                    localtime_r(&tt, &tm);
#endif

                    std::ostringstream oss;
                    oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
                    return oss.str();
                }

                static const char *ToString_(LogLevel level)
                {
                    switch (level)
                    {
                    case LogLevel::Trace:
                        return "TRACE";
                    case LogLevel::Debug:
                        return "DEBUG";
                    case LogLevel::Info:
                        return "INFO";
                    case LogLevel::Warning:
                        return "WARN";
                    case LogLevel::Error:
                        return "ERROR";
                    case LogLevel::Critical:
                        return "CRITICAL";
                    case LogLevel::Off:
                        return "OFF";
                    default:
                        return "UNKNOWN";
                    }
                }

                static bool IsAllowed_(LogLevel level)
                {
                    return static_cast<int>(level) >=
                           static_cast<int>(Config_().level);
                }

                static LoggerConfig &Config_()
                {
                    static LoggerConfig cfg{};
                    return cfg;
                }

                static std::mutex &Mutex_()
                {
                    static std::mutex m;
                    return m;
                }
            };

        } // namespace Logging
    } // namespace Infrastructure
} // namespace TradeSphere
