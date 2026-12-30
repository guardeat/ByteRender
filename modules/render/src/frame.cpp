#include <bytee/render/frame.hpp>

namespace bytee::render {

void Frame::clear() noexcept {
    objects_.clear();
    static_groups_.clear();
    sun.reset();
    background = Frame{}.background;
}

} // namespace bytee::render
