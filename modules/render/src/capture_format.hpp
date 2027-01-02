#pragma once

// What a capture file contains, once for both directions: `Stream_` is a CaptureWriter or a CaptureReader.

#include "byte_stream.hpp"
#include "capture_ids.hpp"
#include "read_back.hpp"

#include <bytee/render/capture.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace bytee::render::detail {

inline constexpr std::uint64_t k_capture_magic = 0x5041434545545942; // "BYTEECAP"
inline constexpr std::uint32_t k_capture_version = 6;                // changes with everything below

// A Frame with its lists open to be filled.
struct FrameContents {
    struct PosedObject {
        Object object;
        std::vector<math::Mat4> joints;
    };
    std::optional<Sun> sun;
    std::optional<Sky> sky;
    math::Vec3 background;
    float time = 0.0f;
    std::vector<Object> objects;
    std::vector<StaticGroupId> static_groups;
    std::vector<PosedObject> posed_objects;
    std::vector<LineVertex> line_vertices;
    std::vector<PointLight> point_lights;
    std::vector<SpotLight> spot_lights;
};

class CaptureWriter : public ByteWriter {
private:
    CaptureIds& ids_;

public:
    explicit CaptureWriter(CaptureIds& ids) noexcept
        : ids_(ids) {}

    template <class Id_>
    void id(const Id_& id) {
        value(ids_.of<Id_>().number_of(id));
    }
    template <class Enum_>
    void enumerator(const Enum_& value_, Enum_ /*last*/) {
        value(value_);
    }
};

class CaptureReader : public ByteReader {
private:
    CaptureIds& ids_;

public:
    CaptureReader(std::span<const std::byte> bytes, CaptureIds& ids) noexcept
        : ByteReader(bytes)
        , ids_(ids) {}

    template <class Id_>
    void id(Id_& id) {
        std::uint32_t number = 0;
        value(number);
        if (const std::optional<Id_> known = ids_.of<Id_>().id_of(number)) {
            id = *known;
        } else {
            fail();
        }
    }
    template <class Enum_>
    void enumerator(Enum_& value_, Enum_ last) {
        value(value_);
        if (value_ > last) {
            value_ = {};
            fail();
        }
    }
};

template <class Stream_>
void exchange(Stream_& stream, bool& flag) {
    auto byte = static_cast<std::uint8_t>(flag ? 1 : 0);
    stream.value(byte);
    flag = byte != 0;
}

template <class Stream_, class Value_>
void exchange_optional(Stream_& stream, std::optional<Value_>& optional) {
    bool exists = optional.has_value();
    exchange(stream, exists);
    if (exists && !optional) {
        optional.emplace();
    }
    if (exists) {
        exchange(stream, *optional);
    }
}

// Values one after the other. Grows by what is really there: a broken count costs nothing.
template <class Stream_, class Value_, class Function_>
void exchange_each(Stream_& stream, std::vector<Value_>& values, Function_ exchange_value) {
    auto count = static_cast<std::uint32_t>(values.size());
    stream.value(count);
    for (std::uint32_t i = 0; i < count && !stream.failed(); ++i) {
        if (i == values.size()) {
            values.emplace_back();
        }
        exchange_value(values[i]);
    }
}

template <class Stream_>
void exchange(Stream_& stream, TexturePixels& texture) {
    stream.value(texture.width);
    stream.value(texture.height);
    stream.enumerator(texture.content, TextureContent::Data);
    stream.enumerator(texture.format, TextureFormat::Bc7);
    stream.value(texture.mip_count);
    stream.list(texture.pixels);
}

template <class Stream_>
void exchange(Stream_& stream, SkyCube& cube) {
    stream.value(cube.size);
    stream.list(cube.pixels);
}

template <class Stream_>
void exchange(Stream_& stream, MaterialDesc& material) {
    stream.value(material.base_color);
    stream.id(material.base_color_texture);
    stream.value(material.metallic);
    stream.value(material.roughness);
    stream.id(material.metallic_roughness_texture);
    stream.id(material.normal_texture);
    stream.value(material.normal_strength);
    stream.value(material.emissive);
    stream.id(material.emissive_texture);
    stream.enumerator(material.alpha_mode, AlphaMode::Transparent);
    stream.value(material.opacity);
    stream.value(material.alpha_cutoff);
    exchange(stream, material.two_sided);
    stream.value(material.surface);
    stream.value(material.parameters);
    stream.value(material.max_offset);
}

template <class Stream_>
void exchange(Stream_& stream, Sphere& sphere) {
    stream.value(sphere);
}

template <class Stream_>
void exchange(Stream_& stream, PackedSkin& skin) {
    stream.list(skin.vertices);
    exchange_each(stream, skin.joint_bounds, [&](std::optional<Sphere>& bounds) { exchange_optional(stream, bounds); });
}

template <class Stream_>
void exchange(Stream_& stream, PackedMesh& mesh) {
    stream.list(mesh.vertices.positions);
    stream.list(mesh.vertices.attributes);
    stream.list(mesh.indices);
    exchange_optional(stream, mesh.skin);
    stream.value(mesh.bounds);
}

template <class Stream_>
void exchange(Stream_& stream, Object& object) {
    stream.id(object.mesh);
    stream.id(object.material);
    stream.value(object.transform);
    stream.value(object.tint);
    stream.value(object.tag);
}

template <class Stream_>
void exchange(Stream_& stream, Sun& sun) {
    stream.value(sun);
}

template <class Stream_>
void exchange(Stream_& stream, Sky& sky) {
    stream.id(sky.texture);
    stream.value(sky.intensity);
    stream.value(sky.haze);
    stream.value(sky.ground);
}

template <class Stream_>
void exchange(Stream_& stream, PointLight& light) {
    stream.value(light.position);
    stream.value(light.color);
    stream.value(light.intensity);
    stream.value(light.range);
    exchange(stream, light.casts_shadows);
    stream.value(light.shadow_start);
}

template <class Stream_>
void exchange(Stream_& stream, SpotLight& light) {
    stream.value(light.position);
    stream.value(light.direction);
    stream.value(light.color);
    stream.value(light.intensity);
    stream.value(light.range);
    stream.value(light.inner_angle);
    stream.value(light.outer_angle);
    exchange(stream, light.casts_shadows);
    stream.value(light.shadow_start);
}

template <class Stream_>
void exchange(Stream_& stream, CaptureView& view) {
    stream.value(view.camera);
    stream.value(view.picture_size);
}

template <class Stream_>
void exchange(Stream_& stream, std::vector<Object>& objects) {
    exchange_each(stream, objects, [&](Object& object) { exchange(stream, object); });
}

template <class Stream_>
void exchange(Stream_& stream, std::vector<CaptureView>& views) {
    exchange_each(stream, views, [&](CaptureView& view) { exchange(stream, view); });
}

template <class Stream_>
void exchange(Stream_& stream, FrameContents& frame) {
    exchange_optional(stream, frame.sun);
    exchange_optional(stream, frame.sky);
    stream.value(frame.background);
    stream.value(frame.time);
    exchange(stream, frame.objects);
    exchange_each(stream, frame.static_groups, [&](StaticGroupId& group) { stream.id(group); });
    exchange_each(stream, frame.posed_objects, [&](FrameContents::PosedObject& posed) {
        exchange(stream, posed.object);
        stream.list(posed.joints);
    });
    stream.list(frame.line_vertices);
    exchange_each(stream, frame.point_lights, [&](PointLight& light) { exchange(stream, light); });
    exchange_each(stream, frame.spot_lights, [&](SpotLight& light) { exchange(stream, light); });
}

} // namespace bytee::render::detail
