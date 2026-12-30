#include "sample_device.hpp"

#include <utility>

namespace bytee::samples {

core::Result<SampleDevice> create_sample_device(core::Logger& logger, std::string_view title) {
    const gpu::InstanceFactory factory{logger};
    core::Result<gpu::Instance> instance = factory.create_instance({.app_name = title, .enable_validation = true});
    if (!instance) {
        return std::move(instance).error();
    }
    core::Result<gpu::Device> device = instance->create_device({.debug_name = "Sample Device"});
    if (!device) {
        return std::move(device).error();
    }
    auto owned = std::make_unique<gpu::Device>(std::move(*device));
    return SampleDevice{.instance = std::move(*instance), .device = std::move(owned)};
}

} // namespace bytee::samples
