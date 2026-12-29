#include "gengine/assets/manifest.hh"

#include <algorithm>
#include <optional>
#include <tuple>

namespace ge::assets {
    namespace {
        std::optional<AssetType> parse_type(std::string_view text) {
            for (const AssetType type :
                 {AssetType::Mesh, AssetType::Texture, AssetType::Scene, AssetType::World, AssetType::Script}) {
                if (to_string(type) == text) {
                    return type;
                }
            }
            return std::nullopt;
        }
    }  // namespace

    std::string write_manifest(std::vector<ManifestEntry> entries) {
        // Full key, so the output never depends on input order.
        std::ranges::sort(entries, [](const ManifestEntry& a, const ManifestEntry& b) {
            return std::tie(a.guid, a.type, a.source) < std::tie(b.guid, b.type, b.source);
        });
        std::string text;
        for (const ManifestEntry& e : entries) {
            text += to_string(e.guid);
            text += ' ';
            text += to_string(e.type);
            text += ' ';
            text += e.source;
            text += '\n';
        }
        return text;
    }

    Result<std::vector<ManifestEntry>> parse_manifest(std::string_view text) {
        std::vector<ManifestEntry> entries;
        u32 line_number = 0;
        while (!text.empty()) {
            ++line_number;
            const auto end = text.find('\n');
            std::string_view line = text.substr(0, end);
            text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
            if (line.ends_with('\r')) {
                line.remove_suffix(1);
            }
            if (line.empty()) {
                continue;
            }
            const auto first = line.find(' ');
            const auto second = first == std::string_view::npos ? first : line.find(' ', first + 1);
            if (second == std::string_view::npos || second + 1 >= line.size()) {
                return make_error(ErrorCode::InvalidArgument, "manifest line {}: expected \"<guid> <type> <source>\"",
                                  line_number);
            }
            const auto guid = parse_guid(line.substr(0, first));
            const auto type = parse_type(line.substr(first + 1, second - first - 1));
            if (!guid || !type) {
                return make_error(ErrorCode::InvalidArgument, "manifest line {}: bad guid or asset type", line_number);
            }
            if (std::ranges::find(entries, *guid, &ManifestEntry::guid) != entries.end()) {
                return make_error(ErrorCode::InvalidArgument, "manifest line {}: duplicate guid {}", line_number,
                                  to_string(*guid));
            }
            entries.push_back(
                ManifestEntry{.guid = *guid, .type = *type, .source = std::string{line.substr(second + 1)}});
        }
        return entries;
    }
}  // namespace ge::assets
