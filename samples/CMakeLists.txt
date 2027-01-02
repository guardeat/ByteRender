# Samples: each is a scene; the window, the device and the loop around it are samples/common's.
bytee_render_add_byteplatform(byteplatform_dir)

add_library(bytee_render_sample_common STATIC
    common/fly_camera.cpp
    common/sample.cpp
    common/sample_device.cpp
    common/sample_window.cpp
    common/screenshot.cpp
)
target_include_directories(bytee_render_sample_common
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/common"
    PRIVATE "${byteplatform_dir}/samples/bytegpu" # a window as ByteGPU wants it
)
target_link_libraries(bytee_render_sample_common PUBLIC bytee::render bytee::platform_glfw)
bytee_render_configure_target(bytee_render_sample_common)

function(bytee_render_add_sample name)
    add_executable(${name} ${name}/main.cpp ${ARGN})
    target_link_libraries(${name} PRIVATE bytee_render_sample_common)
    bytee_render_configure_target(${name})
endfunction()

bytee_render_add_sample(01_shapes)
bytee_render_add_sample(02_materials)
bytee_render_add_sample(03_many_objects)
bytee_render_add_sample(04_skinning)
bytee_render_add_sample(05_day)
bytee_render_add_sample(06_lights)
bytee_render_add_sample(07_garden)
bytee_render_add_sample(09_capture)
bytee_render_add_sample(10_effects 10_effects/fog.cpp)
bytee_add_shaders(10_effects SOURCES 10_effects/fog.frag 10_effects/fullscreen.vert)
bytee_render_add_sample(11_surfaces)
foreach(name IN ITEMS dissolve molten shield)
    bytee_render_add_surface(11_surfaces ${name} FUNCTION 11_surfaces/${name}.glsl)
endforeach()
bytee_render_add_sample(12_island
    12_island/grass.cpp 12_island/land.cpp 12_island/painted_sky.cpp 12_island/props.cpp 12_island/sea.cpp
)
bytee_render_add_surface(12_island sea FUNCTION 12_island/sea.glsl VERTEX_FUNCTION 12_island/sea_vertex.glsl)
bytee_render_add_surface(12_island flag VERTEX_FUNCTION 12_island/flag_vertex.glsl)
bytee_render_add_surface(12_island grass
    FUNCTION 12_island/grass.glsl VERTEX_FUNCTION 12_island/grass_vertex.glsl
)
bytee_render_add_surface(12_island ground FUNCTION 12_island/ground.glsl)
bytee_render_add_surface(12_island palm VERTEX_FUNCTION 12_island/palm_vertex.glsl)
bytee_render_add_sample(13_lamps)
if(TARGET bytee::render_gltf)
    bytee_render_fetch_sample_model(model)
    bytee_render_add_sample(08_model)
    target_link_libraries(08_model PRIVATE bytee::render_gltf)
    target_compile_definitions(08_model PRIVATE SAMPLE_MODEL="${model}")
endif()
