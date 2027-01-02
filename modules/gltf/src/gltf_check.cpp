#include "gltf_check.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace bytee::render::gltf::detail {

namespace {

// An accessor without a buffer view is all zeros: no file size limits how many, so a tiny file could demand any amount
// of memory.
constexpr std::size_t k_max_zeros = std::size_t{1} << 24;

// Equally spaced elements in a buffer view.
struct Elements {
    const cgltf_buffer_view& view;
    std::size_t offset = 0; // in the view
    std::size_t count = 0;
    std::size_t stride = 0;
    std::size_t size = 0; // of one
    std::size_t component_size = 0;
};

bool is_in_its_buffer(const cgltf_buffer_view& view) noexcept {
    return view.offset <= view.buffer->size && view.size <= view.buffer->size - view.offset;
}

// Written with divisions: nothing here can overflow.
bool is_in_its_view(const Elements& elements) noexcept {
    if (elements.count == 0) {
        return true;
    }
    if (elements.stride == 0 || elements.size > elements.view.size ||
        elements.offset > elements.view.size - elements.size) {
        return false;
    }
    const std::size_t room = elements.view.size - elements.size - elements.offset; // behind the first
    return elements.count - 1 <= room / elements.stride;
}

// glTF demands it, and cgltf reads the numbers through pointers of their type.
bool is_aligned(const Elements& elements) noexcept {
    const auto start = reinterpret_cast<std::uintptr_t>(cgltf_buffer_view_data(&elements.view)) + elements.offset;
    return elements.component_size != 0 && start % elements.component_size == 0 &&
           elements.stride % elements.component_size == 0;
}

bool is_readable(const Elements& elements) noexcept {
    return is_in_its_view(elements) && is_aligned(elements);
}

bool is_readable(const cgltf_accessor& accessor) noexcept {
    const std::size_t size = cgltf_calc_size(accessor.type, accessor.component_type);
    const std::size_t component_size = cgltf_component_size(accessor.component_type);
    if (accessor.buffer_view == nullptr) {
        if (accessor.count > k_max_zeros) {
            return false;
        }
    } else if (!is_readable({.view = *accessor.buffer_view,
                             .offset = accessor.offset,
                             .count = accessor.count,
                             .stride = accessor.stride,
                             .size = size,
                             .component_size = component_size})) {
        return false;
    }
    if (!accessor.is_sparse) {
        return true;
    }
    const cgltf_accessor_sparse& sparse = accessor.sparse;
    const std::size_t index_size = cgltf_component_size(sparse.indices_component_type);
    return is_readable({.view = *sparse.indices_buffer_view,
                        .offset = sparse.indices_byte_offset,
                        .count = sparse.count,
                        .stride = index_size,
                        .size = index_size,
                        .component_size = index_size}) &&
           is_readable({.view = *sparse.values_buffer_view,
                        .offset = sparse.values_byte_offset,
                        .count = sparse.count,
                        .stride = size,
                        .size = size,
                        .component_size = component_size});
}

} // namespace

core::Result<void> check_accessors(const cgltf_data& data) {
    for (const cgltf_buffer_view& view : std::span{data.buffer_views, data.buffer_views_count}) {
        if (!is_in_its_buffer(view)) {
            return core::make_error(core::ErrorCode::InvalidArgument, "glTF: a buffer view beyond its buffer");
        }
    }
    for (const cgltf_accessor& accessor : std::span{data.accessors, data.accessors_count}) {
        if (!is_readable(accessor)) {
            return core::make_error(core::ErrorCode::InvalidArgument,
                                    "glTF: an accessor with more numbers than there are, or not aligned");
        }
    }
    return {};
}

} // namespace bytee::render::gltf::detail
