#pragma once

#include <cstdint>
#include <expected>
#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace ge {
    enum class ErrorCode : std::uint8_t { Unknown, InvalidArgument, NotFound, IoError, PlatformError, Unsupported };

    struct Error {
        ErrorCode code = ErrorCode::Unknown;
        std::string message;
    };

    // Engine-wide fallible-return convention. Failures travel as return values, never as exceptions.
    template <typename T = void>
    using Result = std::expected<T, Error>;

    std::string_view to_string(ErrorCode code);

    template <typename... Args>
    std::unexpected<Error> make_error(ErrorCode code, std::format_string<Args...> fmt, Args&&... args) {
        return std::unexpected<Error>(Error{code, std::format(fmt, std::forward<Args>(args)...)});
    }
}  // namespace ge
