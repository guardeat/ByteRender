#include <bytee/render/report.hpp>

namespace bytee::render {

std::string_view to_string(ProblemKind kind) noexcept {
    switch (kind) {
    case ProblemKind::UnknownMesh: return "objects without a mesh, or with a removed one";
    case ProblemKind::UnknownMaterial: return "objects with a removed material";
    case ProblemKind::UnknownStaticGroup: return "removed static groups";
    case ProblemKind::UnknownSkyTexture: return "a sky with a removed texture";
    case ProblemKind::InvalidTransform: return "objects whose transform is not finite";
    case ProblemKind::TooManyLights: return "lights beyond the most a view can have";
    case ProblemKind::TooManyLightShadows: return "lights that shine without the shadows they should cast";
    case ProblemKind::WrongJointCount: return "posed objects whose mesh has no skin, or one of more joints";
    }
    return "unknown";
}

} // namespace bytee::render
