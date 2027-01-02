#include "capture_writer.hpp"

#include "asset_store.hpp"
#include "capture_format.hpp"

#include <algorithm>
#include <utility>

namespace bytee::render::detail {

namespace {

// Finds what a frame uses and still exists.
class AssetCollector {
private:
    const AssetStore::Reader& assets_;
    CaptureIds& ids_;

public:
    AssetCollector(const AssetStore::Reader& assets, CaptureIds& ids) noexcept
        : assets_(assets)
        , ids_(ids) {}

    void collect(const Frame& frame) {
        for (const Object& object : frame.objects()) {
            add(object);
        }
        for (const SkinnedObject& skinned : frame.skinned_objects()) {
            add(skinned.object);
        }
        for (const StaticGroupId id : frame.static_groups()) {
            if (const StaticGroup* group = assets_.static_group(id); group != nullptr && has_a_mesh(*group)) {
                ids_.of<StaticGroupId>().add(id);
                for (const Object& object : group->objects) {
                    add(object);
                }
            }
        }
        if (frame.sky && assets_.sky_texture(frame.sky->texture) != nullptr) {
            ids_.of<SkyTextureId>().add(frame.sky->texture);
        }
    }

private:
    [[nodiscard]] bool has_a_mesh(const StaticGroup& group) const {
        return std::ranges::any_of(group.objects,
                                   [this](const Object& object) { return assets_.mesh(object.mesh) != nullptr; });
    }

    void add(const Object& object) {
        if (assets_.mesh(object.mesh) != nullptr) {
            ids_.of<MeshId>().add(object.mesh);
        }
        const MaterialDesc* material = assets_.materials().find(object.material);
        if (material == nullptr) {
            return;
        }
        ids_.of<MaterialId>().add(object.material);
        for (const TextureId texture : {material->base_color_texture, material->metallic_roughness_texture,
                                        material->normal_texture, material->emissive_texture}) {
            if (assets_.texture(texture) != nullptr) {
                ids_.of<TextureId>().add(texture);
            }
        }
    }
};

template <class Value_>
core::Result<void> write(CaptureWriter& writer, core::Result<Value_> value) {
    if (!value) {
        return std::move(value).error();
    }
    exchange(writer, *value);
    return {};
}

core::Result<void> write_assets(CaptureWriter& writer, gpu::Device& device, const AssetStore::Reader& assets,
                                CaptureIds& ids) {
    const auto write_count = [&writer](const auto& list) { writer.value(static_cast<std::uint32_t>(list.size())); };
    write_count(ids.of<TextureId>().ids());
    for (const TextureId id : ids.of<TextureId>().ids()) {
        BYTEE_TRY(write(writer, read_back_texture(device, *assets.texture(id))));
    }
    write_count(ids.of<SkyTextureId>().ids());
    for (const SkyTextureId id : ids.of<SkyTextureId>().ids()) {
        BYTEE_TRY(write(writer, read_back_sky(device, *assets.sky_texture(id))));
    }
    write_count(ids.of<MaterialId>().ids());
    for (const MaterialId id : ids.of<MaterialId>().ids()) {
        MaterialDesc material = *assets.materials().find(id);
        exchange(writer, material);
    }
    write_count(ids.of<MeshId>().ids());
    for (const MeshId id : ids.of<MeshId>().ids()) {
        BYTEE_TRY(write(writer, read_back(device, assets.geometry(), *assets.mesh(id))));
    }
    write_count(ids.of<StaticGroupId>().ids());
    for (const StaticGroupId id : ids.of<StaticGroupId>().ids()) {
        std::vector<Object> objects = assets.static_group(id)->objects;
        std::erase_if(objects, [&](const Object& object) { return assets.mesh(object.mesh) == nullptr; });
        exchange(writer, objects);
    }
    return {};
}

FrameContents contents_of(const Frame& frame) {
    const auto copy = [](auto values) { return std::vector(values.begin(), values.end()); };
    FrameContents contents{.sun = frame.sun,
                           .sky = frame.sky,
                           .background = frame.background,
                           .time = frame.time,
                           .objects = copy(frame.objects()),
                           .static_groups = copy(frame.static_groups()),
                           .line_vertices = copy(frame.line_vertices()),
                           .point_lights = copy(frame.point_lights()),
                           .spot_lights = copy(frame.spot_lights())};
    for (const SkinnedObject& skinned : frame.skinned_objects()) {
        contents.posed_objects.push_back({.object = skinned.object, .joints = copy(frame.joints(skinned))});
    }
    return contents;
}

} // namespace

core::Result<std::vector<std::byte>> write_capture(const AssetStore& store, const Frame& frame,
                                                   std::span<const CaptureView> views) {
    CaptureIds ids;
    CaptureWriter writer{ids};
    writer.value(k_capture_magic);
    writer.value(k_capture_version);
    {
        const AssetStore::Reader assets{store};
        AssetCollector{assets, ids}.collect(frame);
        BYTEE_TRY(write_assets(writer, store.device(), assets, ids));
    }
    FrameContents contents = contents_of(frame);
    exchange(writer, contents);
    std::vector<CaptureView> view_list{views.begin(), views.end()};
    exchange(writer, view_list);
    return std::move(writer).take();
}

} // namespace bytee::render::detail
