#include "gengine/core/log.hh"

#include <cstdio>
#include <utility>

namespace ge {
    namespace {
        // Function-local static: constructed on first use, avoids static-initialisation-order problems.
        LogSink& sink_storage() {
            static LogSink sink;
            return sink;
        }

        const char* level_name(LogLevel level) {
            switch (level) {
                case LogLevel::Trace:
                    return "TRACE";
                case LogLevel::Info:
                    return "INFO ";
                case LogLevel::Warn:
                    return "WARN ";
                case LogLevel::Error:
                    return "ERROR";
            }
            return "?????";
        }

        void default_sink(LogLevel level, std::string_view message) {
            std::FILE* out = (level >= LogLevel::Warn) ? stderr : stdout;
            std::fprintf(out, "[%s] %.*s\n", level_name(level), static_cast<int>(message.size()), message.data());
        }
    }  // namespace

    void Log::set_sink(LogSink sink) { sink_storage() = std::move(sink); }

    void Log::reset_sink() { sink_storage() = nullptr; }

    void Log::write(LogLevel level, std::string_view message) {
        if (const auto& sink = sink_storage()) {
            sink(level, message);
        } else {
            default_sink(level, message);
        }
    }
}  // namespace ge
