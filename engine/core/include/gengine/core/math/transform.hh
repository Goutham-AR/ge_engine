#pragma once

#include "gengine/core/math/mat4.hh"
#include "gengine/core/math/quat.hh"
#include "gengine/core/math/vec.hh"

namespace ge {
    // Translation, rotation, scale: the decomposed form of an affine transform without shear.
    struct Trs {
        Vec3 translation;
        Quat rotation;
        Vec3 scale{1.0f, 1.0f, 1.0f};
    };

    // translation(T) * to_mat4(R) * scaling(S).
    Mat4 compose(const Trs& trs);
    // Inverse of compose for matrices without shear. A reflection (negative determinant) comes back as a negative
    // scale.x, whichever axes were mirrored: compose(decompose(m)) == m, but the Trs itself may differ.
    Trs decompose(const Mat4& m);
}  // namespace ge
