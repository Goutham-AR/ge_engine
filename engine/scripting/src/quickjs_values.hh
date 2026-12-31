#pragma once

// Conversions between JavaScript values and C++, and ownership of JavaScript values.

#include <quickjs.h>

#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "gengine/core/field_value.hh"

namespace ge::scripting {
    // Owns one reference to a JavaScript value.
    class JsValue {
    public:
        JsValue() = default;
        // Takes over the caller's reference.
        JsValue(JSContext* context, JSValue value) : context_(context), value_(value) {}
        ~JsValue() { reset(); }
        JsValue(const JsValue&) = delete;
        JsValue& operator=(const JsValue&) = delete;
        JsValue(JsValue&& other) noexcept
            : context_(std::exchange(other.context_, nullptr)), value_(std::exchange(other.value_, JS_UNDEFINED)) {}
        JsValue& operator=(JsValue&& other) noexcept {
            if (this != &other) {
                reset();
                context_ = std::exchange(other.context_, nullptr);
                value_ = std::exchange(other.value_, JS_UNDEFINED);
            }
            return *this;
        }

        [[nodiscard]] JSValueConst get() const { return value_; }
        // The caller takes over the reference.
        [[nodiscard]] JSValue release() {
            context_ = nullptr;
            return std::exchange(value_, JS_UNDEFINED);
        }
        // Only a failed call returns this; the error itself is then pending in the context.
        [[nodiscard]] bool is_exception() const { return JS_IsException(value_); }

    private:
        void reset() {
            if (context_ != nullptr) {
                JS_FreeValue(context_, value_);
            }
        }

        JSContext* context_ = nullptr;
        JSValue value_ = JS_UNDEFINED;
    };

    // Throws a TypeError in the script; returns JS_EXCEPTION, which a native function then returns.
    JSValue throw_type_error(JSContext* context, const std::string& message);

    // As String(value) in JavaScript. Empty with an exception pending if that throws.
    std::optional<std::string> to_text(JSContext* context, JSValueConst value);
    // For error messages: never fails, and adds the stack of an Error.
    std::string describe(JSContext* context, JSValueConst value);
    // Describes and clears the pending exception.
    std::string take_exception(JSContext* context);

    JSValue point_to_js(JSContext* context, double x, double y);
    JSValue to_js(JSContext* context, const FieldValue& value);
    // label ("Transform.scale") is for the error. Empty with a TypeError pending if the value does not fit the field.
    std::optional<FieldValue> from_js(JSContext* context, FieldKind kind, JSValueConst value, std::string_view label);
}  // namespace ge::scripting
