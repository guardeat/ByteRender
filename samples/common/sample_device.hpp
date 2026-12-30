#pragma once

#include <bytee/core/log.hpp>
#include <bytee/core/result.hpp>
#include <bytee/gpu/instance_factory.hpp>

#include <memory>
#include <string_view>

namespace bytee::samples {

// The members are destroyed in reverse order: the device before its instance, as ByteGPU requires.
struct SampleDevice {
    gpu::Instance instance;
    std::unique_ptr<gpu::Device> device; // renderers and graphs point to it
};

[[nodiscard]] core::Result<SampleDevice> create_sample_device(core::Logger& logger, std::string_view title);

} // namespace bytee::samples
