# Samples: each is a scene; the window, the device and the loop around it are samples/common's.
bytee_render_add_byteplatform(byteplatform_dir)

add_library(bytee_render_sample_common STATIC common/sample.cpp common/sample_device.cpp common/screenshot.cpp)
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
if(TARGET bytee::render_gltf)
    bytee_render_fetch_sample_model(model)
    bytee_render_add_sample(08_model)
    target_link_libraries(08_model PRIVATE bytee::render_gltf)
    target_compile_definitions(08_model PRIVATE SAMPLE_MODEL="${model}")
endif()
