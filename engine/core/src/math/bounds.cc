#include "gengine/core/math/bounds.hh"

#include "gengine/core/math/vec.hh"

namespace ge {

    Aabb merge(const Aabb& a, const Aabb& b) { return Aabb{ge::min(a.min, b.min), ge::max(a.max, b.max)}; }

    bool contains(const Aabb& box, const Vec3& p) {
        return p.x >= box.min.x && p.x <= box.max.x && p.y >= box.min.y && p.y <= box.max.y && p.z >= box.min.z &&
               p.z <= box.max.z;
    }

    Aabb transform(const Aabb& box, const Mat4& m) {
        Aabb result{};
        for (unsigned i = 0; i < 8; ++i) {
            const Vec3 corner{(i & 1U) ? box.max.x : box.min.x, (i & 2U) ? box.max.y : box.min.y,
                              (i & 4U) ? box.max.z : box.min.z};
            const Vec3 p = transform_point(m, corner);
            if (i == 0) {
                result = Aabb{p, p};
            } else {
                result.min = ge::min(result.min, p);
                result.max = ge::max(result.max, p);
            }
        }
        return result;
    }

    namespace {

        Plane make_plane(const Vec4& v) {
            const Vec3 n{v.x, v.y, v.z};
            const f32 len = length(n);
            return Plane{n / len, v.w / len};
        }

        Vec4 row(const Mat4& m, int i) {
            const auto idx = [&](int c) {
                const Vec4& col = m[c];
                return i == 0 ? col.x : i == 1 ? col.y : i == 2 ? col.z : col.w;
            };
            return Vec4{idx(0), idx(1), idx(2), idx(3)};
        }

    }  // namespace

    Frustum Frustum::from_view_projection(const Mat4& m) {
        const Vec4 r0 = row(m, 0);
        const Vec4 r1 = row(m, 1);
        const Vec4 r2 = row(m, 2);
        const Vec4 r3 = row(m, 3);

        Frustum f;
        f.planes[plane_left] = make_plane(r3 + r0);
        f.planes[plane_right] = make_plane(r3 - r0);
        f.planes[plane_bottom] = make_plane(r3 + r1);
        f.planes[plane_top] = make_plane(r3 - r1);
        f.planes[plane_near] = make_plane(r2);
        f.planes[plane_far] = make_plane(r3 - r2);
        return f;
    }

    bool intersects(const Frustum& frustum, const Aabb& box) {
        for (const Plane& p : frustum.planes) {
            const Vec3 pv{p.normal.x >= 0.0f ? box.max.x : box.min.x, p.normal.y >= 0.0f ? box.max.y : box.min.y,
                          p.normal.z >= 0.0f ? box.max.z : box.min.z};
            if (dot(p.normal, pv) + p.distance < 0.0f) {
                return false;
            }
        }
        return true;
    }

}  // namespace ge
