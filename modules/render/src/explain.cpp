#include "asset_store.hpp"
#include "culling.hpp"
#include "mesh_data.hpp"

#include <bytee/render/explain.hpp>

#include <optional>
#include <span>

namespace bytee::render {

namespace {

// `joints`: none for an object that is not posed.
Visibility explain_object(const Object& object, std::optional<std::span<const math::Mat4>> joints,
                          const detail::AssetStore::Reader& assets, const detail::CullVolume& volume) {
    const detail::Mesh* mesh = assets.mesh(object.mesh);
    if (mesh == nullptr) {
        return assets.is_loading(object.mesh) ? Visibility::LoadingMesh : Visibility::UnknownMesh;
    }
    const bool has_joints = !joints || (mesh->skin && joints->size() >= mesh->skin->joint_bounds.size());
    const Sphere bounds =
        transform_sphere(object.transform,
                         joints && has_joints ? detail::posed_bounds(mesh->skin->joint_bounds, *joints) : mesh->bounds);
    if (!detail::is_finite(bounds)) {
        return Visibility::InvalidTransform;
    }
    const detail::SurfaceTraits& surface = assets.materials().surface(assets.materials().slot(object.material));
    if (!detail::shows(surface, object.tint)) {
        return Visibility::FullyTransparent;
    }
    if (!has_joints) {
        return Visibility::WrongJointCount;
    }
    const detail::SphereTest test = detail::test_sphere(volume, detail::widened(bounds, surface.max_offset));
    if (!test.in_front) {
        return Visibility::BehindCamera;
    }
    if (!test.in_view) {
        return Visibility::OutsideView;
    }
    return test.large_enough ? Visibility::Visible : Visibility::SmallerThanPixel;
}

} // namespace

Visibility explain(const Assets& assets, const Frame& frame, const Camera& camera, core::Extent2D picture_size,
                   std::uint64_t tag) {
    const float aspect = static_cast<float>(picture_size.width) / static_cast<float>(picture_size.height);
    const detail::CullVolume volume = detail::camera_volume(camera, aspect, picture_size.height);
    const detail::AssetStore::Reader reader{*assets.store_};
    std::optional<Visibility> answer;
    const auto look_at = [&](const Object& object, std::optional<std::span<const math::Mat4>> joints) {
        if (object.tag != tag || answer == Visibility::Visible) {
            return;
        }
        const Visibility visibility = explain_object(object, joints, reader, volume);
        if (!answer || visibility == Visibility::Visible) {
            answer = visibility;
        }
    };
    for (const Object& object : frame.objects()) {
        look_at(object, {});
    }
    for (const SkinnedObject& skinned : frame.skinned_objects()) {
        look_at(skinned.object, frame.joints(skinned));
    }
    for (const StaticGroupId id : frame.static_groups()) {
        if (const detail::StaticGroup* group = reader.static_group(id)) {
            for (const Object& object : group->objects) {
                look_at(object, {});
            }
        }
    }
    return answer.value_or(Visibility::NotInFrame);
}

std::string_view to_string(Visibility visibility) noexcept {
    switch (visibility) {
    case Visibility::Visible: return "visible";
    case Visibility::NotInFrame: return "not in the frame";
    case Visibility::UnknownMesh: return "it has no mesh, or a removed one";
    case Visibility::LoadingMesh: return "its mesh is still being loaded";
    case Visibility::InvalidTransform: return "its transform is not finite";
    case Visibility::WrongJointCount: return "it is posed, but its mesh has no skin or one of more joints";
    case Visibility::FullyTransparent: return "fully transparent";
    case Visibility::BehindCamera: return "behind the camera";
    case Visibility::OutsideView: return "outside the view";
    case Visibility::SmallerThanPixel: return "smaller than a pixel";
    }
    return "unknown";
}

} // namespace bytee::render
