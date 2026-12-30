#pragma once

#include <bytee/core/handle.hpp>

namespace bytee::render {

// Names of what Assets keeps. A default-constructed id names nothing; the id of something removed never names what is
// added later.
struct MeshTag;
using MeshId = core::Handle<MeshTag>;

} // namespace bytee::render
