#pragma once

#include <bytee/core/types.hpp>
#include <bytee/render/assets.hpp>
#include <bytee/render/camera.hpp>
#include <bytee/render/frame.hpp>

#include <cstdint>
#include <string_view>

namespace bytee::render {

// Why an object is not in the picture. In the order they are checked: the first that applies is the answer.
enum class Visibility : std::uint8_t {
    Visible, // unless something else hides it: that is not checked
    NotInFrame,
    UnknownMesh, // no mesh, or a removed one
    LoadingMesh, // reserved, but not filled yet
    InvalidTransform,
    WrongJointCount,  // see ProblemKind
    FullyTransparent, // opacity 0
    BehindCamera,     // or closer than Camera::z_near
    OutsideView,
    SmallerThanPixel, // also of size 0
};

// Is the object with this tag in the picture, and if not, why? Uses what draw() culls with, so the two always agree.
// For tools and debugging: it looks at every object of the frame. Of several objects with the tag, a visible one
// decides.
[[nodiscard]] Visibility explain(const Assets& assets, const Frame& frame, const Camera& camera, core::Extent2D picture,
                                 std::uint64_t tag);

[[nodiscard]] std::string_view to_string(Visibility visibility) noexcept;

} // namespace bytee::render
