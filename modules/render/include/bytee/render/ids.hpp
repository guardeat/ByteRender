#pragma once

#include <bytee/core/handle.hpp>

namespace bytee::render {

// Names of what Assets keeps. A default-constructed id names nothing; the id of something removed never names what is
// added later.
struct MeshTag;
struct TextureTag;
struct MaterialTag;
struct StaticGroupTag;
using MeshId = core::Handle<MeshTag>;
using TextureId = core::Handle<TextureTag>;
using MaterialId = core::Handle<MaterialTag>;
using StaticGroupId = core::Handle<StaticGroupTag>;

} // namespace bytee::render
