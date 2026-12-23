#include "gengine/core/error.hh"

namespace ge {
    std::string_view to_string(ErrorCode code) {
        switch (code) {
            case ErrorCode::Unknown:
                return "Unknown";
            case ErrorCode::InvalidArgument:
                return "InvalidArgument";
            case ErrorCode::NotFound:
                return "NotFound";
            case ErrorCode::IoError:
                return "IoError";
            case ErrorCode::PlatformError:
                return "PlatformError";
            case ErrorCode::Unsupported:
                return "Unsupported";
        }
        return "Unknown";
    }
}  // namespace ge
