#pragma once

#include <bytee/core/result.hpp>

#include <cgltf.h>

namespace bytee::render::gltf::detail {

// Whether every number that the accessors promise is in the buffers, which are loaded. To be called before
// cgltf_validate(): that reads indices, but trusts sizes that do not fit into 64 bits once they are multiplied.
[[nodiscard]] core::Result<void> check_accessors(const cgltf_data& data);

} // namespace bytee::render::gltf::detail
