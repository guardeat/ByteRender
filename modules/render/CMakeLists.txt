# bytee::render — meshes, materials, lights and cameras, and how a frame is drawn from them.

add_library(bytee_render STATIC
    src/color.cpp
)
add_library(bytee::render ALIAS bytee_render)
target_include_directories(bytee_render PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(bytee_render PUBLIC cxx_std_23)
target_link_libraries(bytee_render PUBLIC bytee::gpu_graph bytee::math)
bytee_render_configure_target(bytee_render)
