#include "gengine/assets/meta.hh"

#include <string>
#include <string_view>

#include "file_io.hh"

namespace ge::assets {
    namespace {
        constexpr std::string_view kPrefix = "guid = ";

        std::string_view trim(std::string_view text) {
            constexpr std::string_view kSpace = " \t\r\n";
            const auto first = text.find_first_not_of(kSpace);
            if (first == std::string_view::npos) {
                return {};
            }
            return text.substr(first, text.find_last_not_of(kSpace) - first + 1);
        }
    }  // namespace

    std::filesystem::path meta_path(const std::filesystem::path& source) {
        std::filesystem::path path = source;
        path += ".meta";
        return path;
    }

    Result<Guid> read_meta(const std::filesystem::path& source) {
        const auto path = meta_path(source);
        auto text = detail::read_text(path);
        if (!text) {
            return std::unexpected(std::move(text.error()));
        }
        const std::string_view line = trim(*text);
        if (!line.starts_with(kPrefix)) {
            return make_error(ErrorCode::InvalidArgument, "{}: expected \"guid = <32 hex digits>\"", path.string());
        }
        const auto guid = parse_guid(line.substr(kPrefix.size()));
        if (!guid || !guid->valid()) {
            return make_error(ErrorCode::InvalidArgument, "{}: malformed guid", path.string());
        }
        return *guid;
    }

    Result<Guid> ensure_meta(const std::filesystem::path& source) {
        auto existing = read_meta(source);
        if (existing || existing.error().code != ErrorCode::NotFound) {
            return existing;
        }
        const Guid guid = Guid::generate();
        const std::string text = std::string{kPrefix} + to_string(guid) + "\n";
        if (auto written = detail::write_file(meta_path(source), std::as_bytes(std::span{text.data(), text.size()}));
            !written) {
            return std::unexpected(std::move(written.error()));
        }
        return guid;
    }
}  // namespace ge::assets
