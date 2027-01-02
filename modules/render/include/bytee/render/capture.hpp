#pragma once

#include <bytee/core/result.hpp>
#include <bytee/core/types.hpp>
#include <bytee/render/assets.hpp>
#include <bytee/render/camera.hpp>
#include <bytee/render/frame.hpp>

#include <filesystem>
#include <span>
#include <vector>

namespace bytee::render {

// A picture that was drawn: from where, and how large.
struct CaptureView {
    Camera camera;
    core::Extent2D picture_size;
};

// A frame from a file, ready to be drawn again. The ids belong to whoever has it: remove_capture() gives them back.
struct Capture {
    Frame frame;
    std::vector<CaptureView> views;
    std::vector<MeshId> meshes;
    std::vector<TextureId> textures;
    std::vector<SkyTextureId> sky_textures;
    std::vector<MaterialId> materials;
    std::vector<StaticGroupId> static_groups;
};

// Writes a frame with every mesh, texture and material it uses into one file: a wrong or slow picture to look at later,
// elsewhere, or in a test. Drawn again by a renderer with the same description, it looks exactly the same, except for
// the effects of the views, which are not in it. What is removed or not loaded yet stays missing.
//
// For tools: it reads everything back from the GPU, and draws and loads on other threads wait until it is done. The
// file is as large as the assets, and only this version of the library reads it. Fails with IoError, OutOfMemory or
// DeviceLost.
[[nodiscard]] core::Result<void> save_capture(const std::filesystem::path& file, const Assets& assets,
                                              const Frame& frame, std::span<const CaptureView> views);

// Either everything is added or, on failure, nothing. Fails with IoError, InvalidArgument (not a capture, a broken one,
// one of another version, or one with surfaces the renderer does not have), or like Assets.
[[nodiscard]] core::Result<Capture> load_capture(Assets& assets, const std::filesystem::path& file);

void remove_capture(Assets& assets, const Capture& capture);

} // namespace bytee::render
