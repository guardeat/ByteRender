#pragma once

#include "culling.hpp"

#include <bytee/render/bounds.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace bytee::render::detail {

// Volumes that are searched together.
struct VolumeGroup {
    std::uint32_t first = 0;
    std::uint32_t count = 0;
    // Everything they show touches it: what does not is ruled out once for all of them. None: nothing is known.
    std::optional<Sphere> around;
};

// Everything the cameras, the sun and the lights look at. Those of the views come first, in their order.
class Volumes {
private:
    std::vector<CullVolume> all_;
    std::vector<VolumeGroup> groups_; // each volume is in one

public:
    void clear() noexcept {
        all_.clear();
        groups_.clear();
    }
    // Returns its place among all.
    std::uint32_t add(const CullVolume& volume) {
        begin_group({});
        add_to_group(volume);
        return static_cast<std::uint32_t>(all_.size() - 1);
    }
    // For the volumes that are added to it next.
    void begin_group(std::optional<Sphere> around) {
        groups_.push_back({.first = static_cast<std::uint32_t>(all_.size()), .around = around});
    }
    void add_to_group(const CullVolume& volume) {
        all_.push_back(volume);
        ++groups_.back().count;
    }

    [[nodiscard]] std::span<const CullVolume> all() const noexcept { return all_; }
    [[nodiscard]] std::span<const VolumeGroup> groups() const noexcept { return groups_; }
};

} // namespace bytee::render::detail
