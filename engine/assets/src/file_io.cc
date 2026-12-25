#include "file_io.hh"

#include <fstream>
#include <system_error>

namespace ge::assets::detail {
    Result<std::vector<std::byte>> read_file(const std::filesystem::path& path) {
        std::error_code ec;
        const auto status = std::filesystem::status(path, ec);
        if (status.type() == std::filesystem::file_type::not_found) {
            return make_error(ErrorCode::NotFound, "{} not found", path.string());
        }
        if (ec || status.type() != std::filesystem::file_type::regular) {
            return make_error(ErrorCode::IoError, "{} is not a readable file", path.string());
        }
        const auto size = std::filesystem::file_size(path, ec);
        std::ifstream in{path, std::ios::binary};
        if (ec || !in) {
            return make_error(ErrorCode::IoError, "cannot read {}", path.string());
        }
        std::vector<std::byte> bytes(size);
        in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size));
        if (!in && size != 0) {
            return make_error(ErrorCode::IoError, "short read from {}", path.string());
        }
        return bytes;
    }

    Result<std::string> read_text(const std::filesystem::path& path) {
        auto bytes = read_file(path);
        if (!bytes) {
            return std::unexpected(std::move(bytes.error()));
        }
        return std::string{reinterpret_cast<const char*>(bytes->data()), bytes->size()};
    }

    Result<void> write_file(const std::filesystem::path& path, std::span<const std::byte> bytes) {
        // Write beside the target and rename into place, so an interrupted write never leaves a truncated file.
        std::filesystem::path temp = path;
        temp += ".tmp";
        {
            std::ofstream out{temp, std::ios::binary | std::ios::trunc};
            out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            out.close();
            if (!out) {
                std::error_code ignored;
                std::filesystem::remove(temp, ignored);
                return make_error(ErrorCode::IoError, "cannot write {}", path.string());
            }
        }
        std::error_code ec;
        std::filesystem::rename(temp, path, ec);
        if (ec) {
            std::filesystem::remove(temp, ec);
            return make_error(ErrorCode::IoError, "cannot write {}", path.string());
        }
        return {};
    }
}  // namespace ge::assets::detail
