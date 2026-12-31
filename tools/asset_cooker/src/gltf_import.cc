#include "gltf_import.hh"

#include <cgltf.h>

#include <algorithm>
#include <array>
#include <format>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

#include "gengine/assets/meta.hh"
#include "gengine/core/math/bounds.hh"
#include "gengine/core/math/transform.hh"
#include "png_import.hh"

namespace ge::cooker {
    namespace {
        namespace fs = std::filesystem;
        using assets::AssetType;

        constexpr u32 kMaxNodeDepth = 1024;

        struct DataDeleter {
            void operator()(cgltf_data* data) const { cgltf_free(data); }
        };
        using DataPtr = std::unique_ptr<cgltf_data, DataDeleter>;

        std::string_view result_name(cgltf_result result) {
            switch (result) {
                case cgltf_result_data_too_short:
                    return "data too short";
                case cgltf_result_unknown_format:
                    return "unknown format";
                case cgltf_result_invalid_json:
                    return "invalid JSON";
                case cgltf_result_invalid_gltf:
                    return "invalid glTF";
                case cgltf_result_invalid_options:
                    return "invalid options";
                case cgltf_result_file_not_found:
                    return "file not found";
                case cgltf_result_io_error:
                    return "I/O error";
                case cgltf_result_out_of_memory:
                    return "out of memory";
                case cgltf_result_legacy_gltf:
                    return "legacy glTF 1.0";
                default:
                    return "error";
            }
        }

        const cgltf_accessor* find_attribute(const cgltf_primitive& prim, cgltf_attribute_type type) {
            for (cgltf_size i = 0; i < prim.attributes_count; ++i) {
                if (prim.attributes[i].type == type && prim.attributes[i].index == 0) {
                    return prim.attributes[i].data;
                }
            }
            return nullptr;
        }

        template <std::size_t N>
        bool read_floats(const cgltf_accessor& accessor, cgltf_size index, std::array<f32, N>& out) {
            return cgltf_accessor_read_float(&accessor, index, out.data(), N) != 0;
        }

        // cgltf reads sparse indices and accessors without a buffer view as zeros, which would cook silently wrong
        // data. Requiring a buffer view also bounds the count by the file's real size (checked by cgltf_validate).
        Result<void> check_readable(const cgltf_accessor* accessor, std::string_view name, std::string_view where) {
            if (accessor == nullptr) {
                return {};
            }
            if (accessor->is_sparse != 0) {
                return make_error(ErrorCode::Unsupported, "{}: {} uses a sparse accessor, which is not supported",
                                  where, name);
            }
            if (accessor->buffer_view == nullptr) {
                return make_error(ErrorCode::Unsupported, "{}: {} accessor has no buffer view", where, name);
            }
            return {};
        }

        Result<assets::MeshData> convert_primitive(const cgltf_primitive& prim, std::string_view where) {
            if (prim.type != cgltf_primitive_type_triangles) {
                return make_error(ErrorCode::Unsupported, "{}: primitive mode {} is not supported (triangles only)",
                                  where, static_cast<int>(prim.type));
            }
            const cgltf_accessor* positions = find_attribute(prim, cgltf_attribute_type_position);
            const cgltf_accessor* normals = find_attribute(prim, cgltf_attribute_type_normal);
            const cgltf_accessor* uvs = find_attribute(prim, cgltf_attribute_type_texcoord);
            if (positions == nullptr || positions->type != cgltf_type_vec3) {
                return make_error(ErrorCode::Unsupported, "{}: POSITION (vec3) is required", where);
            }
            if (normals == nullptr || normals->type != cgltf_type_vec3 || normals->count != positions->count) {
                return make_error(ErrorCode::Unsupported, "{}: NORMAL (vec3, one per vertex) is required", where);
            }
            if (uvs != nullptr && (uvs->type != cgltf_type_vec2 || uvs->count != positions->count)) {
                return make_error(ErrorCode::Unsupported, "{}: TEXCOORD_0 must be vec2 with one per vertex", where);
            }
            for (const auto& [accessor, name] :
                 {std::pair{positions, "POSITION"}, std::pair{normals, "NORMAL"}, std::pair{uvs, "TEXCOORD_0"},
                  std::pair{static_cast<const cgltf_accessor*>(prim.indices), "indices"}}) {
                if (auto readable = check_readable(accessor, name, where); !readable) {
                    return std::unexpected(std::move(readable.error()));
                }
            }
            if (positions->count > std::numeric_limits<u32>::max()) {
                return make_error(ErrorCode::Unsupported, "{}: too many vertices", where);
            }

            assets::MeshData mesh;
            mesh.vertices.resize(positions->count);
            for (cgltf_size i = 0; i < positions->count; ++i) {
                std::array<f32, 3> p{};
                std::array<f32, 3> n{};
                std::array<f32, 2> t{};
                if (!read_floats(*positions, i, p) || !read_floats(*normals, i, n) ||
                    (uvs != nullptr && !read_floats(*uvs, i, t))) {
                    return make_error(ErrorCode::InvalidArgument, "{}: cannot read vertex {}", where, i);
                }
                mesh.vertices[i] = assets::MeshVertex{
                    .position = {p[0], p[1], p[2]}, .normal = {n[0], n[1], n[2]}, .uv = {t[0], t[1]}};
            }

            const auto vertex_count = static_cast<u32>(positions->count);
            if (prim.indices != nullptr) {
                mesh.indices.resize(prim.indices->count);
                for (cgltf_size i = 0; i < prim.indices->count; ++i) {
                    const cgltf_size index = cgltf_accessor_read_index(prim.indices, i);
                    if (index >= vertex_count) {
                        return make_error(ErrorCode::InvalidArgument, "{}: index {} out of range", where, index);
                    }
                    mesh.indices[i] = static_cast<u32>(index);
                }
            } else {
                mesh.indices.resize(vertex_count);
                for (u32 i = 0; i < vertex_count; ++i) {
                    mesh.indices[i] = i;
                }
            }
            if (mesh.indices.empty() || mesh.indices.size() % 3 != 0) {
                return make_error(ErrorCode::InvalidArgument, "{}: {} indices is not a whole number of triangles",
                                  where, mesh.indices.size());
            }

            mesh.bounds = Aabb{.min = mesh.vertices[0].position, .max = mesh.vertices[0].position};
            for (const auto& v : mesh.vertices) {
                mesh.bounds = merge(mesh.bounds, Aabb{.min = v.position, .max = v.position});
            }
            return mesh;
        }

        class Importer {
        public:
            Importer(const cgltf_data& data, fs::path file, fs::path root, std::string relative, const Guid& guid)
                : data_(data),
                  file_(std::move(file)),
                  root_(std::move(root)),
                  relative_(std::move(relative)),
                  guid_(guid) {}

            Result<std::vector<CookedOutput>> run() {
                const cgltf_scene* scene = data_.scene != nullptr   ? data_.scene
                                           : data_.scenes_count > 0 ? &data_.scenes[0]
                                                                    : nullptr;
                if (scene == nullptr) {
                    return make_error(ErrorCode::Unsupported, "file has no scenes");
                }
                if (auto meshes = cook_meshes(); !meshes) {
                    return std::unexpected(std::move(meshes.error()));
                }
                for (cgltf_size i = 0; i < scene->nodes_count; ++i) {
                    if (auto added = add_node(*scene->nodes[i], -1, 0); !added) {
                        return std::unexpected(std::move(added.error()));
                    }
                }
                // The loader rejects longer names, so fail here and not at runtime.
                for (const assets::SceneNode& node : scene_.nodes) {
                    if (node.name.size() > assets::kMaxNameLength) {
                        return make_error(ErrorCode::Unsupported, "node name of {} bytes is longer than {}",
                                          node.name.size(), assets::kMaxNameLength);
                    }
                }
                outputs_.push_back(CookedOutput{
                    .guid = guid_, .type = AssetType::Scene, .source = relative_, .bytes = assets::serialize(scene_)});
                return std::move(outputs_);
            }

        private:
            [[nodiscard]] u32 primitive_index(const cgltf_mesh& mesh, cgltf_size primitive) const {
                return mesh_base_[static_cast<std::size_t>(&mesh - data_.meshes)] + static_cast<u32>(primitive);
            }

            Result<void> cook_meshes() {
                u32 next = 0;
                for (cgltf_size m = 0; m < data_.meshes_count; ++m) {
                    mesh_base_.push_back(next);
                    const cgltf_mesh& mesh = data_.meshes[m];
                    for (cgltf_size p = 0; p < mesh.primitives_count; ++p, ++next) {
                        const std::string where = std::format("mesh {} primitive {}", m, p);
                        auto converted = convert_primitive(mesh.primitives[p], where);
                        if (!converted) {
                            return std::unexpected(std::move(converted.error()));
                        }
                        outputs_.push_back(CookedOutput{.guid = derive_guid(guid_, "mesh", next),
                                                        .type = AssetType::Mesh,
                                                        .source = std::format("{}#mesh{}", relative_, next),
                                                        .bytes = assets::serialize(*converted)});
                    }
                }
                return {};
            }

            // Null Guid for an untextured material.
            Result<Guid> texture_for(const cgltf_material* material) {
                if (material == nullptr || material->has_pbr_metallic_roughness == 0) {
                    return Guid{};
                }
                const cgltf_texture* texture = material->pbr_metallic_roughness.base_color_texture.texture;
                if (texture == nullptr || texture->image == nullptr) {
                    return Guid{};
                }
                const auto index = static_cast<u32>(texture->image - data_.images);
                if (const auto it = images_.find(index); it != images_.end()) {
                    return it->second;
                }
                auto guid = resolve_image(*texture->image, index);
                if (guid) {
                    images_.emplace(index, *guid);
                }
                return guid;
            }

            Result<Guid> resolve_image(const cgltf_image& image, u32 index) {
                if (image.buffer_view != nullptr) {  // embedded (.glb): cooked as a sub-asset
                    const auto* bytes = reinterpret_cast<const std::byte*>(cgltf_buffer_view_data(image.buffer_view));
                    if (bytes == nullptr) {
                        return make_error(ErrorCode::InvalidArgument, "image {} has no data", index);
                    }
                    auto decoded = decode_png(std::span{bytes, image.buffer_view->size});
                    if (!decoded) {
                        return make_error(decoded.error().code, "image {}: {}", index, decoded.error().message);
                    }
                    const Guid guid = derive_guid(guid_, "image", index);
                    outputs_.push_back(CookedOutput{.guid = guid,
                                                    .type = AssetType::Texture,
                                                    .source = std::format("{}#image{}", relative_, index),
                                                    .bytes = assets::serialize(*decoded)});
                    return guid;
                }
                if (image.uri == nullptr) {
                    return make_error(ErrorCode::InvalidArgument, "image {} has neither a uri nor a buffer view",
                                      index);
                }
                std::string uri = image.uri;
                if (uri.starts_with("data:")) {
                    return make_error(ErrorCode::Unsupported,
                                      "image {}: data-URI images are not supported; use a PNG file or a .glb", index);
                }
                cgltf_decode_uri(uri.data());
                uri.resize(std::char_traits<char>::length(uri.c_str()));
                std::error_code ec;
                const fs::path path = fs::weakly_canonical(file_.parent_path() / fs::path{uri}, ec);
                if (ec) {
                    return make_error(ErrorCode::IoError, "image \"{}\": {}", uri, ec.message());
                }
                std::string extension = path.extension().string();
                std::ranges::transform(extension, extension.begin(), [](unsigned char c) { return std::tolower(c); });
                if (extension != ".png") {
                    return make_error(ErrorCode::Unsupported, "image {} (\"{}\") is not PNG; only PNG is supported",
                                      index, uri);
                }
                const fs::path relative = path.lexically_relative(root_);
                if (relative.empty() || *relative.begin() == "..") {
                    return make_error(ErrorCode::InvalidArgument, "image \"{}\" is outside the source directory", uri);
                }
                if (!fs::is_regular_file(path, ec)) {
                    return make_error(ErrorCode::NotFound, "image \"{}\" not found", uri);
                }
                return assets::ensure_meta(path);  // the PNG is cooked separately as a standalone texture
            }

            Result<void> add_node(const cgltf_node& node, i32 parent, u32 depth) {
                if (depth > kMaxNodeDepth) {
                    return make_error(ErrorCode::Unsupported, "node hierarchy deeper than {}", kMaxNodeDepth);
                }
                const auto node_index = static_cast<std::size_t>(&node - data_.nodes);
                assets::SceneNode out;
                out.name = node.name != nullptr ? std::string{node.name} : std::format("node{}", node_index);
                out.parent = parent;
                if (node.has_matrix != 0) {
                    Mat4 m;
                    for (int c = 0; c < 4; ++c) {
                        const auto at = static_cast<std::size_t>(c) * 4;
                        m[c] = Vec4{node.matrix[at], node.matrix[at + 1], node.matrix[at + 2], node.matrix[at + 3]};
                    }
                    const Trs trs = decompose(m);
                    out.translation = trs.translation;
                    out.rotation = trs.rotation;
                    out.scale = trs.scale;
                } else {
                    if (node.has_translation != 0) {
                        out.translation = Vec3{node.translation[0], node.translation[1], node.translation[2]};
                    }
                    if (node.has_rotation != 0) {
                        out.rotation = Quat{node.rotation[0], node.rotation[1], node.rotation[2], node.rotation[3]};
                    }
                    if (node.has_scale != 0) {
                        out.scale = Vec3{node.scale[0], node.scale[1], node.scale[2]};
                    }
                }

                const cgltf_mesh* mesh = node.mesh;
                if (mesh != nullptr && mesh->primitives_count == 1) {
                    if (auto material = apply_material(out, *mesh, 0); !material) {
                        return material;
                    }
                }
                const auto self = static_cast<i32>(scene_.nodes.size());
                const std::string name = out.name;
                scene_.nodes.push_back(std::move(out));

                if (mesh != nullptr && mesh->primitives_count > 1) {
                    for (cgltf_size p = 0; p < mesh->primitives_count; ++p) {
                        assets::SceneNode part{.name = std::format("{}#{}", name, p), .parent = self};
                        if (auto material = apply_material(part, *mesh, p); !material) {
                            return material;
                        }
                        scene_.nodes.push_back(std::move(part));
                    }
                }
                for (cgltf_size i = 0; i < node.children_count; ++i) {
                    if (auto child = add_node(*node.children[i], self, depth + 1); !child) {
                        return child;
                    }
                }
                return {};
            }

            Result<void> apply_material(assets::SceneNode& out, const cgltf_mesh& mesh, cgltf_size primitive) {
                out.mesh = derive_guid(guid_, "mesh", primitive_index(mesh, primitive));
                const cgltf_material* material = mesh.primitives[primitive].material;
                // glTF defaults to white, fully metallic and fully rough, including primitives with no material.
                out.metallic = 1.0f;
                if (material != nullptr) {
                    const auto& pbr = material->pbr_metallic_roughness;
                    out.metallic = pbr.metallic_factor;
                    out.roughness = pbr.roughness_factor;
                    if (!out.valid_material_factors()) {
                        return make_error(ErrorCode::InvalidArgument, "node {}: material factors must be in [0, 1]",
                                          out.name);
                    }
                    const f32* c = pbr.base_color_factor;
                    out.base_color = Vec4{c[0], c[1], c[2], c[3]};
                }
                auto texture = texture_for(material);
                if (!texture) {
                    return std::unexpected(std::move(texture.error()));
                }
                out.texture = *texture;
                return {};
            }

            const cgltf_data& data_;
            fs::path file_;
            fs::path root_;
            std::string relative_;
            Guid guid_;
            std::vector<u32> mesh_base_;
            std::map<u32, Guid> images_;
            assets::SceneData scene_;
            std::vector<CookedOutput> outputs_;
        };
    }  // namespace

    Result<std::vector<CookedOutput>> import_gltf(const fs::path& file, const fs::path& source_root,
                                                  const std::string& relative, const Guid& guid) {
        cgltf_options options{};
        cgltf_data* raw = nullptr;
        const std::string path = file.string();
        if (const cgltf_result r = cgltf_parse_file(&options, path.c_str(), &raw); r != cgltf_result_success) {
            return make_error(ErrorCode::InvalidArgument, "cannot parse: {}", result_name(r));
        }
        const DataPtr data{raw};
        if (const cgltf_result r = cgltf_load_buffers(&options, data.get(), path.c_str()); r != cgltf_result_success) {
            return make_error(ErrorCode::InvalidArgument, "cannot load buffers: {}", result_name(r));
        }
        if (const cgltf_result r = cgltf_validate(data.get()); r != cgltf_result_success) {
            return make_error(ErrorCode::InvalidArgument, "validation failed: {}", result_name(r));
        }
        // No required extension is supported: cgltf would otherwise read compressed (Draco, meshopt) accessors
        // as zeros and drop WebP/Basis textures, cooking silently wrong data.
        if (data->extensions_required_count > 0) {
            return make_error(ErrorCode::Unsupported, "required extension {} is not supported",
                              data->extensions_required[0]);
        }
        std::error_code ec;
        const fs::path root = fs::weakly_canonical(source_root, ec);
        if (ec) {
            return make_error(ErrorCode::IoError, "cannot resolve source directory: {}", ec.message());
        }
        return Importer{*data, file, root, relative, guid}.run();
    }
}  // namespace ge::cooker
