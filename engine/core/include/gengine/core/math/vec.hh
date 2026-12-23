#pragma once

#include <algorithm>
#include <cmath>

#include "gengine/core/math/common.hh"
#include "gengine/core/types.hh"

namespace ge {

    struct Vec2 {
        f32 x = 0;
        f32 y = 0;

        friend constexpr bool operator==(const Vec2& a, const Vec2& b) = default;

        friend constexpr Vec2 operator+(const Vec2& a, const Vec2& b) { return {a.x + b.x, a.y + b.y}; }
        friend constexpr Vec2 operator-(const Vec2& a, const Vec2& b) { return {a.x - b.x, a.y - b.y}; }
        friend constexpr Vec2 operator-(const Vec2& a) { return {-a.x, -a.y}; }
        friend constexpr Vec2 operator*(const Vec2& a, const Vec2& b) { return {a.x * b.x, a.y * b.y}; }
        friend constexpr Vec2 operator*(const Vec2& a, f32 s) { return {a.x * s, a.y * s}; }
        friend constexpr Vec2 operator/(const Vec2& a, const Vec2& b) { return {a.x / b.x, a.y / b.y}; }
        friend constexpr Vec2 operator/(const Vec2& a, f32 s) { return {a.x / s, a.y / s}; }
        friend constexpr Vec2 operator*(f32 s, const Vec2& a) { return {s * a.x, s * a.y}; }
        constexpr Vec2& operator+=(const Vec2& o) {
            x += o.x;
            y += o.y;
            return *this;
        }
        constexpr Vec2& operator-=(const Vec2& o) {
            x -= o.x;
            y -= o.y;
            return *this;
        }
        constexpr Vec2& operator*=(const Vec2& o) {
            x *= o.x;
            y *= o.y;
            return *this;
        }
        constexpr Vec2& operator*=(f32 s) {
            x *= s;
            y *= s;
            return *this;
        }
        constexpr Vec2& operator/=(const Vec2& o) {
            x /= o.x;
            y /= o.y;
            return *this;
        }
        constexpr Vec2& operator/=(f32 s) {
            x /= s;
            y /= s;
            return *this;
        }
    };

    constexpr f32 dot(const Vec2& a, const Vec2& b) { return a.x * b.x + a.y * b.y; }
    constexpr f32 length_squared(const Vec2& v) { return dot(v, v); }
    inline f32 length(const Vec2& v) { return std::sqrt(length_squared(v)); }
    inline f32 distance(const Vec2& a, const Vec2& b) { return length(b - a); }
    // Zero-length input yields the zero vector (never NaN).
    inline Vec2 normalize(const Vec2& v) {
        const f32 len_sq = length_squared(v);
        if (len_sq == 0.0f) {
            return {};
        }
        return v / std::sqrt(len_sq);
    }
    constexpr Vec2 lerp(const Vec2& a, const Vec2& b, f32 t) { return a + (b - a) * t; }
    constexpr Vec2 min(const Vec2& a, const Vec2& b) { return {std::min(a.x, b.x), std::min(a.y, b.y)}; }
    constexpr Vec2 max(const Vec2& a, const Vec2& b) { return {std::max(a.x, b.x), std::max(a.y, b.y)}; }
    constexpr bool approx_equal(const Vec2& a, const Vec2& b, f32 epsilon = 1e-5f) {
        return approx_equal(a.x, b.x, epsilon) && approx_equal(a.y, b.y, epsilon);
    }

    struct Vec3 {
        f32 x = 0;
        f32 y = 0;
        f32 z = 0;

        friend constexpr bool operator==(const Vec3& a, const Vec3& b) = default;

        friend constexpr Vec3 operator+(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
        friend constexpr Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
        friend constexpr Vec3 operator-(const Vec3& a) { return {-a.x, -a.y, -a.z}; }
        friend constexpr Vec3 operator*(const Vec3& a, const Vec3& b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
        friend constexpr Vec3 operator*(const Vec3& a, f32 s) { return {a.x * s, a.y * s, a.z * s}; }
        friend constexpr Vec3 operator/(const Vec3& a, const Vec3& b) { return {a.x / b.x, a.y / b.y, a.z / b.z}; }
        friend constexpr Vec3 operator/(const Vec3& a, f32 s) { return {a.x / s, a.y / s, a.z / s}; }
        friend constexpr Vec3 operator*(f32 s, const Vec3& a) { return {s * a.x, s * a.y, s * a.z}; }
        constexpr Vec3& operator+=(const Vec3& o) {
            x += o.x;
            y += o.y;
            z += o.z;
            return *this;
        }
        constexpr Vec3& operator-=(const Vec3& o) {
            x -= o.x;
            y -= o.y;
            z -= o.z;
            return *this;
        }
        constexpr Vec3& operator*=(const Vec3& o) {
            x *= o.x;
            y *= o.y;
            z *= o.z;
            return *this;
        }
        constexpr Vec3& operator*=(f32 s) {
            x *= s;
            y *= s;
            z *= s;
            return *this;
        }
        constexpr Vec3& operator/=(const Vec3& o) {
            x /= o.x;
            y /= o.y;
            z /= o.z;
            return *this;
        }
        constexpr Vec3& operator/=(f32 s) {
            x /= s;
            y /= s;
            z /= s;
            return *this;
        }
    };

    constexpr f32 dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    constexpr f32 length_squared(const Vec3& v) { return dot(v, v); }
    inline f32 length(const Vec3& v) { return std::sqrt(length_squared(v)); }
    inline f32 distance(const Vec3& a, const Vec3& b) { return length(b - a); }
    // Zero-length input yields the zero vector (never NaN).
    inline Vec3 normalize(const Vec3& v) {
        const f32 len_sq = length_squared(v);
        if (len_sq == 0.0f) {
            return {};
        }
        return v / std::sqrt(len_sq);
    }
    constexpr Vec3 lerp(const Vec3& a, const Vec3& b, f32 t) { return a + (b - a) * t; }
    constexpr Vec3 min(const Vec3& a, const Vec3& b) {
        return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)};
    }
    constexpr Vec3 max(const Vec3& a, const Vec3& b) {
        return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)};
    }
    constexpr bool approx_equal(const Vec3& a, const Vec3& b, f32 epsilon = 1e-5f) {
        return approx_equal(a.x, b.x, epsilon) && approx_equal(a.y, b.y, epsilon) && approx_equal(a.z, b.z, epsilon);
    }

    struct alignas(16) Vec4 {
        f32 x = 0;
        f32 y = 0;
        f32 z = 0;
        f32 w = 0;

        friend constexpr bool operator==(const Vec4& a, const Vec4& b) = default;

        friend constexpr Vec4 operator+(const Vec4& a, const Vec4& b) {
            return {a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w};
        }
        friend constexpr Vec4 operator-(const Vec4& a, const Vec4& b) {
            return {a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w};
        }
        friend constexpr Vec4 operator-(const Vec4& a) { return {-a.x, -a.y, -a.z, -a.w}; }
        friend constexpr Vec4 operator*(const Vec4& a, const Vec4& b) {
            return {a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w};
        }
        friend constexpr Vec4 operator*(const Vec4& a, f32 s) { return {a.x * s, a.y * s, a.z * s, a.w * s}; }
        friend constexpr Vec4 operator/(const Vec4& a, const Vec4& b) {
            return {a.x / b.x, a.y / b.y, a.z / b.z, a.w / b.w};
        }
        friend constexpr Vec4 operator/(const Vec4& a, f32 s) { return {a.x / s, a.y / s, a.z / s, a.w / s}; }
        friend constexpr Vec4 operator*(f32 s, const Vec4& a) { return {s * a.x, s * a.y, s * a.z, s * a.w}; }
        constexpr Vec4& operator+=(const Vec4& o) {
            x += o.x;
            y += o.y;
            z += o.z;
            w += o.w;
            return *this;
        }
        constexpr Vec4& operator-=(const Vec4& o) {
            x -= o.x;
            y -= o.y;
            z -= o.z;
            w -= o.w;
            return *this;
        }
        constexpr Vec4& operator*=(const Vec4& o) {
            x *= o.x;
            y *= o.y;
            z *= o.z;
            w *= o.w;
            return *this;
        }
        constexpr Vec4& operator*=(f32 s) {
            x *= s;
            y *= s;
            z *= s;
            w *= s;
            return *this;
        }
        constexpr Vec4& operator/=(const Vec4& o) {
            x /= o.x;
            y /= o.y;
            z /= o.z;
            w /= o.w;
            return *this;
        }
        constexpr Vec4& operator/=(f32 s) {
            x /= s;
            y /= s;
            z /= s;
            w /= s;
            return *this;
        }
    };

    constexpr f32 dot(const Vec4& a, const Vec4& b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
    constexpr f32 length_squared(const Vec4& v) { return dot(v, v); }
    inline f32 length(const Vec4& v) { return std::sqrt(length_squared(v)); }
    inline f32 distance(const Vec4& a, const Vec4& b) { return length(b - a); }
    // Zero-length input yields the zero vector (never NaN).
    inline Vec4 normalize(const Vec4& v) {
        const f32 len_sq = length_squared(v);
        if (len_sq == 0.0f) {
            return {};
        }
        return v / std::sqrt(len_sq);
    }
    constexpr Vec4 lerp(const Vec4& a, const Vec4& b, f32 t) { return a + (b - a) * t; }
    constexpr Vec4 min(const Vec4& a, const Vec4& b) {
        return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z), std::min(a.w, b.w)};
    }
    constexpr Vec4 max(const Vec4& a, const Vec4& b) {
        return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z), std::max(a.w, b.w)};
    }
    constexpr bool approx_equal(const Vec4& a, const Vec4& b, f32 epsilon = 1e-5f) {
        return approx_equal(a.x, b.x, epsilon) && approx_equal(a.y, b.y, epsilon) && approx_equal(a.z, b.z, epsilon) &&
               approx_equal(a.w, b.w, epsilon);
    }

    constexpr Vec3 cross(const Vec3& a, const Vec3& b) {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    }

    constexpr Vec3 xyz(const Vec4& v) { return {v.x, v.y, v.z}; }
    constexpr Vec4 vec4(const Vec3& v, f32 w) { return {v.x, v.y, v.z, w}; }

}  // namespace ge
