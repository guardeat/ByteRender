#include <bytee/render/frame.hpp>

namespace bytee::render {

void Frame::clear() noexcept {
    objects_.clear();
    background = {};
}

} // namespace bytee::render
