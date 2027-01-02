#pragma once

#include <bytee/core/pool.hpp>
#include <bytee/gpu/handles.hpp>
#include <bytee/render/ids.hpp>

#include <optional>

namespace bytee::render::detail {

using TextureTable = core::Pool<std::optional<gpu::Texture>, TextureTag>; // none: reserved

// nullptr: there is none, or not yet.
[[nodiscard]] inline const gpu::Texture* find_texture(const TextureTable& textures, TextureId id) noexcept {
    const std::optional<gpu::Texture>* found = textures.try_get(id);
    return found != nullptr && *found ? &**found : nullptr;
}

} // namespace bytee::render::detail
