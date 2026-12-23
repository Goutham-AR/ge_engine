#pragma once

#include <cstdint>
#include <format>
#include <functional>
#include <string_view>
#include <utility>

namespace ge {
    enum class LogLevel : std::uint8_t { Trace, Info, Warn, Error };

    using LogSink = std::function<void(LogLevel, std::string_view)>;

    // Global logger. Not thread-safe yet; revisit in Milestone 8 (job system).
    class Log {
    public:
        // Replace where messages go. An empty sink (or reset_sink) restores the default stdout/stderr sink.
        static void set_sink(LogSink sink);
        static void reset_sink();

        static void write(LogLevel level, std::string_view message);

        template <typename... Args>
        static void trace(std::format_string<Args...> fmt, Args&&... args) {
            write(LogLevel::Trace, std::format(fmt, std::forward<Args>(args)...));
        }

        template <typename... Args>
        static void info(std::format_string<Args...> fmt, Args&&... args) {
            write(LogLevel::Info, std::format(fmt, std::forward<Args>(args)...));
        }

        template <typename... Args>
        static void warn(std::format_string<Args...> fmt, Args&&... args) {
            write(LogLevel::Warn, std::format(fmt, std::forward<Args>(args)...));
        }

        template <typename... Args>
        static void error(std::format_string<Args...> fmt, Args&&... args) {
            write(LogLevel::Error, std::format(fmt, std::forward<Args>(args)...));
        }
    };
}  // namespace ge
