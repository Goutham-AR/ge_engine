#include <mach-o/dyld.h>

#include <cstdint>
#include <string>
#include <system_error>

#include "gengine/platform/executable_path.hh"

namespace ge {
    Result<std::filesystem::path> executable_path() {
        std::uint32_t size = 0;
        _NSGetExecutablePath(nullptr, &size);  // fails, but tells the size
        std::string buffer(size, '\0');
        if (_NSGetExecutablePath(buffer.data(), &size) != 0) {
            return make_error(ErrorCode::PlatformError, "cannot find the running program's path");
        }
        std::error_code ec;
        auto path = std::filesystem::canonical(buffer.c_str(), ec);
        if (ec) {
            return make_error(ErrorCode::PlatformError, "cannot resolve {}: {}", buffer.c_str(), ec.message());
        }
        return path;
    }
}  // namespace ge
