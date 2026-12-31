#pragma once

#include <bytee/render/ids.hpp>

#include <cstdint>
#include <optional>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace bytee::render::detail {

// Files name assets by number: 1 is the first of its kind in the file, 0 is none.
template <class Id_>
class NumberedIds {
private:
    std::vector<Id_> ids_;
    std::unordered_map<Id_, std::uint32_t> numbers_;

public:
    void add(Id_ id) {
        if (numbers_.try_emplace(id, static_cast<std::uint32_t>(ids_.size() + 1)).second) {
            ids_.push_back(id);
        }
    }

    [[nodiscard]] const std::vector<Id_>& ids() const noexcept { return ids_; }
    [[nodiscard]] std::uint32_t number_of(Id_ id) const {
        const auto found = numbers_.find(id);
        return found != numbers_.end() ? found->second : 0;
    }
    // None: there is no such number.
    [[nodiscard]] std::optional<Id_> id_of(std::uint32_t number) const {
        if (number == 0) {
            return Id_{};
        }
        return number <= ids_.size() ? std::optional{ids_[number - 1]} : std::nullopt;
    }
};

// All assets of a capture.
class CaptureIds {
private:
    std::tuple<NumberedIds<TextureId>, NumberedIds<SkyTextureId>, NumberedIds<MaterialId>, NumberedIds<MeshId>,
               NumberedIds<StaticGroupId>>
        kinds_;

public:
    template <class Id_>
    [[nodiscard]] NumberedIds<Id_>& of() noexcept {
        return std::get<NumberedIds<Id_>>(kinds_);
    }
};

} // namespace bytee::render::detail
