#include "cook.hh"

#include <algorithm>
#include <format>
#include <fstream>
#include <map>
#include <system_error>
#include <utility>

#include "gengine/assets/manifest.hh"
#include "gengine/assets/meta.hh"
#include "gengine/core/file_io.hh"
#include "gltf_import.hh"
#include "png_import.hh"
#include "script_import.hh"

namespace ge::cooker {
    namespace {
        namespace fs = std::filesystem;
        using assets::AssetType;

        std::string lower_extension(const fs::path& path) {
            std::string ext = path.extension().string();
            std::ranges::transform(ext, ext.begin(),
                                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return ext;
        }

        fs::path output_path(const fs::path& output, const CookedOutput& cooked) {
            return output / (to_string(cooked.guid) + "." + std::string{assets::extension(cooked.type)});
        }

        bool write_bytes(const fs::path& path, std::span<const std::byte> bytes) {
            std::ofstream out{path, std::ios::binary | std::ios::trunc};
            out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            out.close();
            return static_cast<bool>(out);
        }

        // Writes every output under a temporary name, then renames them all; on any failure nothing remains.
        Result<void> write_all(const fs::path& output, const std::vector<CookedOutput>& outputs) {
            std::vector<fs::path> temps;
            auto discard = [&] {
                std::error_code ec;
                for (const auto& t : temps) {
                    fs::remove(t, ec);
                }
            };
            for (const CookedOutput& cooked : outputs) {
                fs::path temp = output_path(output, cooked);
                temp += ".tmp";
                temps.push_back(temp);
                if (!write_bytes(temp, cooked.bytes)) {
                    discard();
                    return make_error(ErrorCode::IoError, "cannot write {}", temp.string());
                }
            }
            for (std::size_t i = 0; i < outputs.size(); ++i) {
                std::error_code ec;
                fs::rename(temps[i], output_path(output, outputs[i]), ec);
                if (ec) {
                    discard();
                    for (std::size_t j = 0; j < i; ++j) {  // also undo the ones already renamed into place
                        fs::remove(output_path(output, outputs[j]), ec);
                    }
                    return make_error(ErrorCode::IoError, "cannot write {}", output_path(output, outputs[i]).string());
                }
            }
            return {};
        }

        bool is_asset(const fs::path& file) {
            const std::string ext = lower_extension(file);
            if (ext == ".ts") {
                return lower_extension(file.stem()) != ".d";  // declarations hold no code
            }
            return ext == ".png" || ext == ".gltf" || ext == ".glb" || ext == ".scene";
        }

        Result<CookedOutput> cook_single(const fs::path& file, const fs::path& source, const fs::path& output,
                                         const std::string& relative, const Guid& guid, const CookOptions& options) {
            const auto cooked = [&](AssetType type) {
                return [&, type](const auto& data) {
                    return CookedOutput{
                        .guid = guid, .type = type, .source = relative, .bytes = assets::serialize(data)};
                };
            };
            const std::string ext = lower_extension(file);
            if (ext == ".png") {
                return import_png(file).transform(cooked(AssetType::Texture));
            }
            if (ext == ".scene") {
                return read_text(file).and_then(assets::parse_scene_text).transform(cooked(AssetType::World));
            }
            return import_script(source, relative, options.esbuild, output / (to_string(guid) + ".js.tmp"))
                .transform(cooked(AssetType::Script));
        }

        Result<std::vector<CookedOutput>> cook_one(const fs::path& file, const fs::path& source, const fs::path& output,
                                                   const std::string& relative, const CookOptions& options) {
            auto guid = assets::ensure_meta(file);
            if (!guid) {
                return std::unexpected(std::move(guid.error()));
            }
            if (const std::string ext = lower_extension(file); ext == ".gltf" || ext == ".glb") {
                return import_gltf(file, source, relative, *guid);
            }
            auto cooked = cook_single(file, source, output, relative, *guid, options);
            if (!cooked) {
                return std::unexpected(std::move(cooked.error()));
            }
            std::vector<CookedOutput> outputs;
            outputs.push_back(std::move(*cooked));
            return outputs;
        }
    }  // namespace

    CookReport cook_directory(const fs::path& source, const fs::path& output, const CookOptions& options) {
        CookReport report;
        std::error_code ec;
        if (!fs::is_directory(source, ec)) {
            report.errors.push_back(std::format("{}: source directory not found", source.string()));
            return report;
        }
        fs::create_directories(output, ec);
        if (ec) {
            report.errors.push_back(std::format("{}: cannot create output directory", output.string()));
            return report;
        }

        // Sorted by relative path so cooking order (and thus any generated .meta) never depends on the filesystem.
        std::map<std::string, fs::path> files;
        // Non-throwing iteration: an unreadable entry is reported, never thrown.
        for (fs::recursive_directory_iterator it{source, ec}, end; !ec && it != end; it.increment(ec)) {
            std::error_code type_ec;
            if (it->is_regular_file(type_ec) && is_asset(it->path())) {
                files.emplace(it->path().lexically_relative(source).generic_string(), it->path());
            }
        }
        if (ec) {
            report.errors.push_back(std::format("{}: cannot list directory: {}", source.string(), ec.message()));
            return report;
        }

        std::vector<assets::ManifestEntry> manifest;
        std::map<Guid, std::string> owners;  // guid -> source, to catch copied .meta files
        for (const auto& [relative, file] : files) {
            auto outputs = cook_one(file, source, output, relative, options);
            if (outputs) {
                const auto clash =
                    std::ranges::find_if(*outputs, [&](const CookedOutput& c) { return owners.contains(c.guid); });
                if (clash != outputs->end()) {
                    const std::string message = std::format("guid {} is already used by {} (copied .meta?)",
                                                            to_string(clash->guid), owners.at(clash->guid));
                    outputs = make_error(ErrorCode::InvalidArgument, "{}", message);
                }
            }
            if (outputs) {
                if (auto written = write_all(output, *outputs); !written) {
                    outputs = std::unexpected(std::move(written.error()));
                }
            }
            if (!outputs) {
                report.errors.push_back(std::format("{}: {}", relative, outputs.error().message));
                continue;
            }
            for (CookedOutput& cooked : *outputs) {
                owners.emplace(cooked.guid, cooked.source);
                manifest.push_back(
                    assets::ManifestEntry{.guid = cooked.guid, .type = cooked.type, .source = cooked.source});
                ++report.cooked;
            }
        }

        const std::string text = assets::write_manifest(std::move(manifest));
        if (auto written =
                write_file(output / assets::kManifestFile, std::as_bytes(std::span{text.data(), text.size()}));
            !written) {
            report.errors.push_back(std::move(written.error().message));
        }
        return report;
    }
}  // namespace ge::cooker
