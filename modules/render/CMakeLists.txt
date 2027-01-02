# bytee::render — meshes, materials, lights and cameras, and how a frame is drawn from them.

add_library(bytee_render STATIC
    src/ambient_occlusion.cpp
    src/asset_store.cpp
    src/asset_store_static_groups.cpp
    src/assets.cpp
    src/bloom.cpp
    src/camera.cpp
    src/capture.cpp
    src/capture_loader.cpp
    src/capture_writer.cpp
    src/cascades.cpp
    src/color.cpp
    src/culling.cpp
    src/dds.cpp
    src/default_textures.cpp
    src/draw_list.cpp
    src/explain.cpp
    src/file.cpp
    src/fixed_resources.cpp
    src/frame.cpp
    src/frame_buffers.cpp
    src/geometry_store.cpp
    src/gpu_types.cpp
    src/light_grid.cpp
    src/light_shadows.cpp
    src/line_pass.cpp
    src/material_table.cpp
    src/mesh_data.cpp
    src/mesh_pipelines.cpp
    src/mesh_recorder.cpp
    src/mesh_upload.cpp
    src/packed_mesh.cpp
    src/picture.cpp
    src/pipelines.cpp
    src/range_allocator.cpp
    src/read_back.cpp
    src/renderer.cpp
    src/renderer_state.cpp
    src/report.cpp
    src/resolve_pass.cpp
    src/scene_items.cpp
    src/scene_pass.cpp
    src/shadow_pass.cpp
    src/shapes.cpp
    src/skin_pass.cpp
    src/skinned_vertices.cpp
    src/skinning.cpp
    src/sky_cube.cpp
    src/sky_light_pass.cpp
    src/static_group.cpp
    src/texture_format.cpp
    src/texture_upload.cpp
    src/tone_map_pass.cpp
    src/upload_buffer.cpp
    src/visible_scene.cpp
)
add_library(bytee::render ALIAS bytee_render)
target_include_directories(bytee_render PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(bytee_render PUBLIC cxx_std_23)
target_link_libraries(bytee_render PUBLIC bytee::gpu_graph bytee::math)
bytee_add_shaders(bytee_render NAMESPACE bytee::render::shaders
    SOURCES shaders/ambient_occlusion.frag shaders/ambient_occlusion_apply.frag shaders/bloom_down.frag shaders/bloom_up.frag
            shaders/fullscreen.vert shaders/lines.vert shaders/lines.frag shaders/mesh.vert shaders/mesh.frag
            shaders/mesh_masked.frag shaders/mesh_transparent.frag shaders/resolve.frag
            shaders/shadow.vert shaders/shadow_masked.vert shaders/shadow_masked.frag
            shaders/skin.comp shaders/sky.vert shaders/sky.frag shaders/sky_light.comp shaders/tone_map.frag
)
bytee_render_configure_target(bytee_render)
