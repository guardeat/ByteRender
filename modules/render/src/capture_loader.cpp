#include "capture_loader.hpp"

#include "asset_store.hpp"

namespace bytee::render::detail {

namespace {

core::Error broken() {
    return core::make_error(core::ErrorCode::InvalidArgument, "capture: the file is broken");
}

} // namespace

core::Result<void> CaptureLoader::load() {
    std::uint64_t magic = 0;
    std::uint32_t version = 0;
    reader_.value(magic);
    reader_.value(version);
    if (magic != k_capture_magic || version != k_capture_version) {
        return core::make_error(core::ErrorCode::InvalidArgument,
                                "capture: not a capture, or one of another version of the library");
    }
    BYTEE_TRY(load_assets());
    return load_frame();
}

template <class Value_, class Id_, class Add_>
core::Result<void> CaptureLoader::load_all(std::vector<Id_>& added, Add_ add) {
    std::uint32_t count = 0;
    reader_.value(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        Value_ value;
        exchange(reader_, value);
        if (reader_.failed()) {
            return broken();
        }
        const core::Result<Id_> id = add(value);
        if (!id) {
            return id.error();
        }
        added.push_back(*id);
        ids_.of<Id_>().add(*id);
    }
    return {};
}

core::Result<void> CaptureLoader::load_assets() {
    BYTEE_TRY(load_all<TexturePixels>(capture_.textures, [this](const TexturePixels& texture) {
        return store_.add_texture({.width = texture.width,
                                   .height = texture.height,
                                   .pixels = texture.pixels,
                                   .content = texture.content,
                                   .format = texture.format,
                                   .mip_count = texture.mip_count,
                                   .debug_name = "capture"});
    }));
    BYTEE_TRY(load_all<SkyCube>(capture_.sky_textures,
                                [this](const SkyCube& cube) { return store_.add_sky_texture(cube, "capture"); }));
    BYTEE_TRY(load_all<MaterialDesc>(capture_.materials,
                                     [this](const MaterialDesc& material) { return store_.add_material(material); }));
    BYTEE_TRY(load_all<PackedMesh>(capture_.meshes, [this](const PackedMesh& mesh) {
        return is_valid(mesh) ? store_.add_mesh(mesh, "capture") : core::Result<MeshId>{broken()};
    }));
    return load_all<std::vector<Object>>(capture_.static_groups, [this](const std::vector<Object>& objects) {
        return store_.add_static_group(objects);
    });
}

core::Result<void> CaptureLoader::load_frame() {
    FrameContents contents;
    exchange(reader_, contents);
    exchange(reader_, capture_.views);
    if (reader_.failed() || !reader_.at_end() || contents.line_vertices.size() % 2 != 0) {
        return broken();
    }
    Frame& frame = capture_.frame;
    frame.sun = contents.sun;
    frame.sky = contents.sky;
    frame.background = contents.background;
    frame.time = contents.time;
    for (const Object& object : contents.objects) {
        frame.add(object);
    }
    for (const StaticGroupId group : contents.static_groups) {
        frame.add(group);
    }
    for (const FrameContents::PosedObject& posed : contents.posed_objects) {
        frame.add(posed.object, posed.joints);
    }
    frame.add_lines(contents.line_vertices);
    for (const PointLight& light : contents.point_lights) {
        frame.add_light(light);
    }
    for (const SpotLight& light : contents.spot_lights) {
        frame.add_light(light);
    }
    return {};
}

} // namespace bytee::render::detail
