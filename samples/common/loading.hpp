#pragma once

#include <bytee/core/result.hpp>
#include <bytee/render/assets.hpp>

#include <span>
#include <utility>

namespace bytee::samples {

// Adds several assets in a row and keeps the first error, so that a scene's load() reads as a list.
class Loader {
private:
    render::Assets& assets_;
    core::Result<void> result_;

public:
    explicit Loader(render::Assets& assets) noexcept
        : assets_(assets) {}

    [[nodiscard]] render::MeshId mesh(const render::MeshDesc& desc) { return keep(assets_.add_mesh(desc)); }
    [[nodiscard]] render::TextureId texture(const render::TextureDesc& desc) { return keep(assets_.add_texture(desc)); }
    [[nodiscard]] render::MaterialId material(const render::MaterialDesc& desc) {
        return keep(assets_.add_material(desc));
    }
    [[nodiscard]] render::StaticGroupId static_group(std::span<const render::Object> objects) {
        return keep(assets_.add_static_group(objects));
    }

    [[nodiscard]] core::Result<void> result() && { return std::move(result_); }

private:
    template <class Id_>
    [[nodiscard]] Id_ keep(core::Result<Id_> added) {
        if (added) {
            return *added;
        }
        if (result_) {
            result_ = std::move(added).error();
        }
        return {};
    }
};

} // namespace bytee::samples
