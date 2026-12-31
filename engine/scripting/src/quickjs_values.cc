#include "quickjs_values.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <span>
#include <type_traits>
#include <variant>

namespace ge::scripting {
    namespace {
        constexpr std::array<const char*, 4> kAxes{"x", "y", "z", "w"};

        template <typename T, std::size_t N>
        JSValue numbers_to_js(JSContext* context, const std::array<T, N>& values) {
            JsValue object{context, JS_NewObject(context)};
            for (std::size_t i = 0; i < values.size() && !object.is_exception(); ++i) {
                if (JS_SetPropertyStr(context, object.get(), kAxes.at(i),
                                      JS_NewFloat64(context, static_cast<double>(values[i]))) < 0) {
                    return JS_EXCEPTION;
                }
            }
            return object.release();
        }

        // Empty if the value is not a number that fits, without an exception.
        std::optional<f32> to_f32(JSContext* context, JSValueConst value) {
            double number = 0;
            if (!JS_IsNumber(value) || JS_ToFloat64(context, &number, value) < 0 ||
                !(std::abs(number) <= static_cast<double>(std::numeric_limits<f32>::max()))) {
                return std::nullopt;
            }
            return static_cast<f32>(number);
        }

        std::optional<u32> to_u32(JSContext* context, JSValueConst value) {
            double number = 0;
            if (!JS_IsNumber(value) || JS_ToFloat64(context, &number, value) < 0 ||
                !(number >= 0 && number <= static_cast<double>(std::numeric_limits<u32>::max())) ||
                std::trunc(number) != number) {
                return std::nullopt;
            }
            return static_cast<u32>(number);
        }

        // Fills out from the properties x, y, z, w. False with an exception pending if one is missing or wrong.
        bool read_numbers(JSContext* context, JSValueConst value, std::string_view label, std::span<f32> out) {
            for (std::size_t i = 0; i < out.size(); ++i) {
                JsValue axis;
                if (JS_IsObject(value)) {
                    axis = JsValue{context, JS_GetPropertyStr(context, value, kAxes.at(i))};
                }
                if (axis.is_exception()) {
                    return false;
                }
                const auto number = to_f32(context, axis.get());
                if (!number) {
                    throw_type_error(context, std::format("{} needs finite numbers {}", label,
                                                          out.size() == 3 ? "x, y and z" : "x, y, z and w"));
                    return false;
                }
                out[i] = *number;
            }
            return true;
        }

        std::optional<FieldValue> refuse(JSContext* context, std::string_view label, std::string_view needs) {
            throw_type_error(context, std::format("{} needs {}", label, needs));
            return std::nullopt;
        }

        std::optional<FieldValue> quat_from_js(JSContext* context, JSValueConst value, std::string_view label) {
            std::array<f32, 4> n{};
            if (!read_numbers(context, value, label, n)) {
                return std::nullopt;
            }
            const Quat quat{n[0], n[1], n[2], n[3]};
            const f32 length_squared = dot(quat, quat);
            if (!(length_squared > 0) || !std::isfinite(length_squared)) {
                return refuse(context, label, "a rotation, not a quaternion of length 0");
            }
            return normalize(quat);
        }
    }  // namespace

    JSValue throw_type_error(JSContext* context, const std::string& message) {
        return JS_ThrowTypeError(context, "%s", message.c_str());
    }

    std::optional<std::string> to_text(JSContext* context, JSValueConst value) {
        std::size_t length = 0;
        const char* text = JS_ToCStringLen(context, &length, value);
        if (text == nullptr) {
            return std::nullopt;
        }
        std::string result(text, length);
        JS_FreeCString(context, text);
        return result;
    }

    std::string describe(JSContext* context, JSValueConst value) {
        std::optional<std::string> text = to_text(context, value);
        if (!text) {
            JS_FreeValue(context, JS_GetException(context));
            return "a value that cannot be shown";
        }
        if (JS_IsError(value)) {
            const JsValue stack{context, JS_GetPropertyStr(context, value, "stack")};
            if (JS_IsString(stack.get())) {
                if (const auto lines = to_text(context, stack.get()); lines && !lines->empty()) {
                    *text += "\n" + lines->substr(0, lines->find_last_not_of('\n') + 1);
                }
            }
            JS_FreeValue(context, JS_GetException(context));  // reading the stack may have failed
        }
        return *text;
    }

    std::string take_exception(JSContext* context) {
        const JsValue exception{context, JS_GetException(context)};
        if (JS_IsNull(exception.get())) {
            // QuickJS throws null when there is not even memory for an error object.
            return "null (out of memory, unless the script threw null)";
        }
        return describe(context, exception.get());
    }

    JSValue point_to_js(JSContext* context, double x, double y) { return numbers_to_js(context, std::array{x, y}); }

    JSValue to_js(JSContext* context, const FieldValue& value) {
        return std::visit(
            [&](const auto& v) -> JSValue {
                using T = std::remove_cvref_t<decltype(v)>;
                if constexpr (std::is_same_v<T, f32>) {
                    return JS_NewFloat64(context, static_cast<double>(v));
                } else if constexpr (std::is_same_v<T, u32>) {
                    return JS_NewUint32(context, v);
                } else if constexpr (std::is_same_v<T, bool>) {
                    return JS_NewBool(context, v);
                } else if constexpr (std::is_same_v<T, Vec3>) {
                    return numbers_to_js(context, std::array{v.x, v.y, v.z});
                } else if constexpr (std::is_same_v<T, std::string>) {
                    return JS_NewStringLen(context, v.data(), v.size());
                } else if constexpr (std::is_same_v<T, Guid>) {
                    const std::string text = to_string(v);
                    return JS_NewStringLen(context, text.data(), text.size());
                } else {
                    return numbers_to_js(context, std::array{v.x, v.y, v.z, v.w});
                }
            },
            value);
    }

    std::optional<FieldValue> from_js(JSContext* context, FieldKind kind, JSValueConst value, std::string_view label) {
        switch (kind) {
            case FieldKind::F32:
                if (const auto number = to_f32(context, value)) {
                    return *number;
                }
                return refuse(context, label, "a finite number");
            case FieldKind::U32:
                if (const auto number = to_u32(context, value)) {
                    return *number;
                }
                return refuse(context, label, "a whole number from 0 to 4294967295");
            case FieldKind::Bool:
                if (JS_IsBool(value)) {
                    return JS_ToBool(context, value) != 0;
                }
                return refuse(context, label, "true or false");
            case FieldKind::Vec3: {
                std::array<f32, 3> n{};
                if (!read_numbers(context, value, label, n)) {
                    return std::nullopt;
                }
                return Vec3{n[0], n[1], n[2]};
            }
            case FieldKind::Vec4: {
                std::array<f32, 4> n{};
                if (!read_numbers(context, value, label, n)) {
                    return std::nullopt;
                }
                return Vec4{n[0], n[1], n[2], n[3]};
            }
            case FieldKind::Quat:
                return quat_from_js(context, value, label);
            case FieldKind::String:
                if (JS_IsString(value)) {
                    return to_text(context, value);
                }
                return refuse(context, label, "a string");
            case FieldKind::Guid:
                if (JS_IsString(value)) {
                    if (const auto guid = parse_guid(to_text(context, value).value_or(""))) {
                        return *guid;
                    }
                }
                return refuse(context, label, "an asset id: 32 lowercase hex digits");
        }
        return refuse(context, label, "a kind of value that scripts do not support");
    }
}  // namespace ge::scripting
