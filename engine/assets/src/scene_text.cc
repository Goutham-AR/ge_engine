#include "gengine/assets/scene_text.hh"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <span>
#include <system_error>
#include <unordered_map>
#include <utility>

#ifdef __APPLE__
#include <xlocale.h>
#else
#include <locale.h>
#endif

namespace ge::assets {
    namespace {
        constexpr std::string_view kHeader = "gengine-scene 1";
        constexpr std::string_view kEntity = "entity ";
        constexpr std::string_view kParent = "parent ";

        std::string format_id(u64 id) { return std::format("{:016x}", id); }

        // Exactly the form format_id produces, and not 0.
        std::optional<u64> parse_id(std::string_view text) {
            constexpr std::string_view kDigits = "0123456789abcdef";
            u64 id = 0;
            if (text.size() != 16 || text.find_first_not_of(kDigits) != std::string_view::npos ||
                std::from_chars(text.data(), text.data() + text.size(), id, 16).ec != std::errc{} || id == 0) {
                return std::nullopt;
            }
            return id;
        }

        // Component and field names: C++ identifiers, optionally with "::" for components from a namespace.
        bool is_name(std::string_view text) {
            return !text.empty() && std::ranges::all_of(text, [](char c) {
                return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
                       c == ':';
            });
        }

        class SceneParser {
        public:
            Result<SceneText> parse(std::string_view text) {
                std::string_view line = next_line(text);
                if (line != kHeader) {
                    return error(line_, R"(expected "{}", found "{}")", kHeader, line);
                }
                while (!text.empty()) {
                    line = next_line(text);
                    const auto indent = line.find_first_not_of(' ');
                    if (indent == std::string_view::npos) {
                        continue;  // blank
                    }
                    if (auto ok = parse_line(indent, line.substr(indent)); !ok) {
                        return std::unexpected(std::move(ok.error()));
                    }
                }
                if (auto ok = check_parents(); !ok) {
                    return std::unexpected(std::move(ok.error()));
                }
                return std::move(scene_);
            }

        private:
            template <typename... Args>
            static std::unexpected<Error> error(u32 line, std::format_string<Args...> fmt, Args&&... args) {
                return make_error(ErrorCode::InvalidArgument, "line {}: {}", line,
                                  std::format(fmt, std::forward<Args>(args)...));
            }

            std::string_view next_line(std::string_view& text) {
                ++line_;
                const auto end = text.find('\n');
                std::string_view line = text.substr(0, end);
                text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
                if (line.ends_with('\r')) {
                    line.remove_suffix(1);
                }
                return line;
            }

            Result<void> parse_line(std::size_t indent, std::string_view text) {
                if (indent == 0) {
                    return parse_entity(text);
                }
                if (indent == 2 && !scene_.entities.empty()) {
                    return text.starts_with(kParent) ? parse_parent(text) : parse_component(text);
                }
                if (indent == 4 && !scene_.entities.empty() && !scene_.entities.back().components.empty()) {
                    return parse_field(text);
                }
                return error(line_, "\"{}\" is indented by {} spaces, which does not fit here", text, indent);
            }

            Result<void> parse_entity(std::string_view text) {
                const auto id = text.starts_with(kEntity) ? parse_id(text.substr(kEntity.size())) : std::nullopt;
                if (!id) {
                    return error(line_, R"(expected "entity <16 hex digits>", found "{}")", text);
                }
                if (!index_by_id_.emplace(*id, scene_.entities.size()).second) {
                    return error(line_, "entity {} is already defined", format_id(*id));
                }
                scene_.entities.push_back(SceneTextEntity{.id = *id, .line = line_});
                parent_lines_.push_back(0);
                return {};
            }

            Result<void> parse_parent(std::string_view text) {
                const auto id = parse_id(text.substr(kParent.size()));
                if (!id) {
                    return error(line_, R"(expected "parent <16 hex digits>", found "{}")", text);
                }
                if (parent_lines_.back() != 0) {
                    return error(line_, "the entity already has a parent");
                }
                scene_.entities.back().parent = *id;
                parent_lines_.back() = line_;
                return {};
            }

            Result<void> parse_component(std::string_view text) {
                if (!is_name(text)) {
                    return error(line_, "expected a component name, found \"{}\"", text);
                }
                auto& components = scene_.entities.back().components;
                if (std::ranges::find(components, text, &SceneTextComponent::type) != components.end()) {
                    return error(line_, "the entity already has a {}", text);
                }
                components.push_back(SceneTextComponent{.type = std::string{text}, .line = line_, .fields = {}});
                return {};
            }

            Result<void> parse_field(std::string_view text) {
                const auto space = text.find(' ');
                const std::string_view name = text.substr(0, space);
                if (!is_name(name) || space == std::string_view::npos || space + 1 == text.size()) {
                    return error(line_, R"(expected "<field> <value>", found "{}")", text);
                }
                SceneTextComponent& component = scene_.entities.back().components.back();
                if (std::ranges::find(component.fields, name, &SceneTextField::name) != component.fields.end()) {
                    return error(line_, "{} already has a value for {}", component.type, name);
                }
                component.fields.push_back(SceneTextField{
                    .name = std::string{name}, .value = std::string{text.substr(space + 1)}, .line = line_});
                return {};
            }

            [[nodiscard]] Result<void> check_parents() const {
                enum class State : u8 { Pending, Visiting, Done };
                std::vector<State> states(scene_.entities.size(), State::Pending);
                std::vector<std::size_t> chain;
                for (std::size_t start = 0; start < states.size(); ++start) {
                    // Walk up until a root or an entity known to lead to one.
                    chain.clear();
                    std::size_t at = start;
                    while (states[at] == State::Pending) {
                        states[at] = State::Visiting;
                        chain.push_back(at);
                        const u64 parent = scene_.entities[at].parent;
                        if (parent == 0) {
                            break;
                        }
                        const auto it = index_by_id_.find(parent);
                        if (it == index_by_id_.end()) {
                            return error(parent_lines_[at], "parent {} is not in the file", format_id(parent));
                        }
                        at = it->second;
                        if (states[at] == State::Visiting) {
                            return error(parent_lines_[at], "entity {} is its own ancestor",
                                         format_id(scene_.entities[at].id));
                        }
                    }
                    for (const std::size_t index : chain) {
                        states[index] = State::Done;
                    }
                }
                return {};
            }

            SceneText scene_;
            std::vector<u32> parent_lines_;  // one per entity; 0 for a root
            std::unordered_map<u64, std::size_t> index_by_id_;
            u32 line_ = 0;
        };

        void append_number(std::string& out, f32 value) {
            std::array<char, 32> buffer{};
            const auto [end, ec] = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
            out.append(buffer.data(), end);  // 32 characters hold any shortest f32, so ec is never set
        }

        std::string format_numbers(std::span<const f32> values) {
            std::string out;
            for (const f32 value : values) {
                if (!out.empty()) {
                    out += ' ';
                }
                append_number(out, value);
            }
            return out;
        }

        std::string format_string(std::string_view value) {
            std::string out = "\"";
            for (const char c : value) {
                switch (c) {
                    case '"':
                        out += "\\\"";
                        break;
                    case '\\':
                        out += "\\\\";
                        break;
                    case '\n':
                        out += "\\n";
                        break;
                    case '\t':
                        out += "\\t";
                        break;
                    default:
                        out += c;
                }
            }
            out += '"';
            return out;
        }

        // Not std::from_chars: libc++ before LLVM 20 has none for floats. The explicit locale keeps "." the decimal
        // point whatever locale the program has set.
        std::optional<f32> parse_number(std::string_view text) {
            if (text.empty() || text.find_first_not_of("0123456789+-.eE") != std::string_view::npos) {
                return std::nullopt;
            }
            static const locale_t c_locale = newlocale(LC_ALL_MASK, "C", nullptr);
            const std::string terminated{text};
            char* end = nullptr;
            const f32 value = strtof_l(terminated.c_str(), &end, c_locale);
            if (end != terminated.c_str() + terminated.size() || !std::isfinite(value)) {
                return std::nullopt;
            }
            return value;
        }

        // N numbers separated by single spaces.
        template <std::size_t N>
        std::optional<std::array<f32, N>> parse_numbers(std::string_view text) {
            std::array<f32, N> values{};
            for (std::size_t i = 0; i < N; ++i) {
                const auto space = i + 1 < N ? text.find(' ') : text.size();
                if (space == std::string_view::npos) {
                    return std::nullopt;
                }
                const auto value = parse_number(text.substr(0, space));
                if (!value) {
                    return std::nullopt;
                }
                values.at(i) = *value;
                text.remove_prefix(std::min(space + 1, text.size()));
            }
            return values;
        }

        std::optional<std::string> parse_string(std::string_view text) {
            if (text.size() < 2 || !text.starts_with('"') || !text.ends_with('"')) {
                return std::nullopt;
            }
            text = text.substr(1, text.size() - 2);
            std::string out;
            for (std::size_t i = 0; i < text.size(); ++i) {
                if (text[i] == '"') {
                    return std::nullopt;  // the string ended before the line did
                }
                if (text[i] != '\\') {
                    out += text[i];
                    continue;
                }
                if (++i == text.size()) {
                    return std::nullopt;  // the backslash escapes the closing quote
                }
                switch (text[i]) {
                    case '"':
                    case '\\':
                        out += text[i];
                        break;
                    case 'n':
                        out += '\n';
                        break;
                    case 't':
                        out += '\t';
                        break;
                    default:
                        return std::nullopt;
                }
            }
            return out;
        }

        std::optional<FieldValue> try_parse(FieldKind kind, std::string_view text) {
            switch (kind) {
                case FieldKind::F32:
                    return parse_number(text);
                case FieldKind::U32: {
                    u32 value = 0;
                    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
                    if (ec != std::errc{} || end != text.data() + text.size()) {
                        return std::nullopt;
                    }
                    return value;
                }
                case FieldKind::Bool:
                    if (text != "true" && text != "false") {
                        return std::nullopt;
                    }
                    return text == "true";
                case FieldKind::Vec3:
                    return parse_numbers<3>(text).transform([](const auto& v) { return Vec3{v[0], v[1], v[2]}; });
                case FieldKind::Vec4:
                    return parse_numbers<4>(text).transform([](const auto& v) { return Vec4{v[0], v[1], v[2], v[3]}; });
                case FieldKind::Quat:
                    return parse_numbers<4>(text).transform([](const auto& v) { return Quat{v[0], v[1], v[2], v[3]}; });
                case FieldKind::String:
                    return parse_string(text);
                case FieldKind::Guid:
                    return parse_guid(text);
            }
            return std::nullopt;
        }

        std::string_view expected_form(FieldKind kind) {
            switch (kind) {
                case FieldKind::F32:
                    return "a number";
                case FieldKind::U32:
                    return "a whole number from 0 to 4294967295";
                case FieldKind::Bool:
                    return "true or false";
                case FieldKind::Vec3:
                    return "3 numbers";
                case FieldKind::Vec4:
                case FieldKind::Quat:
                    return "4 numbers";
                case FieldKind::String:
                    return "text in double quotes";
                case FieldKind::Guid:
                    return "32 hex digits";
            }
            return "a value";
        }
    }  // namespace

    std::string write_scene_text(const SceneText& scene) {
        std::vector<const SceneTextEntity*> ordered;
        ordered.reserve(scene.entities.size());
        for (const SceneTextEntity& entity : scene.entities) {
            ordered.push_back(&entity);
        }
        std::ranges::sort(ordered, {}, &SceneTextEntity::id);

        std::string out{kHeader};
        out += '\n';
        for (const SceneTextEntity* entity : ordered) {
            out += std::format("\n{}{}\n", kEntity, format_id(entity->id));
            if (entity->parent != 0) {
                out += std::format("  {}{}\n", kParent, format_id(entity->parent));
            }
            for (const SceneTextComponent& component : entity->components) {
                out += std::format("  {}\n", component.type);
                for (const SceneTextField& field : component.fields) {
                    out += std::format("    {} {}\n", field.name, field.value);
                }
            }
        }
        return out;
    }

    Result<SceneText> parse_scene_text(std::string_view text) { return SceneParser{}.parse(text); }

    std::string format_value(const FieldValue& value) {
        return std::visit(
            []<typename T>(const T& v) -> std::string {
                if constexpr (std::is_same_v<T, f32>) {
                    return format_numbers(std::array{v});
                } else if constexpr (std::is_same_v<T, u32>) {
                    return std::to_string(v);
                } else if constexpr (std::is_same_v<T, bool>) {
                    return v ? "true" : "false";
                } else if constexpr (std::is_same_v<T, Vec3>) {
                    return format_numbers(std::array{v.x, v.y, v.z});
                } else if constexpr (std::is_same_v<T, Vec4> || std::is_same_v<T, Quat>) {
                    return format_numbers(std::array{v.x, v.y, v.z, v.w});
                } else if constexpr (std::is_same_v<T, std::string>) {
                    return format_string(v);
                } else {
                    return to_string(v);
                }
            },
            value);
    }

    Result<FieldValue> parse_value(FieldKind kind, std::string_view text) {
        auto value = try_parse(kind, text);
        if (!value) {
            return make_error(ErrorCode::InvalidArgument, "expected {}, found \"{}\"", expected_form(kind), text);
        }
        return std::move(*value);
    }
}  // namespace ge::assets
