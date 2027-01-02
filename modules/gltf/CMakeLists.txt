# bytee::render_gltf — glTF files into Assets. Optional.

# The readers, in a target of their own without our warning flags.
bytee_render_fetch_gltf_readers(reader_dirs)
add_library(bytee_render_gltf_readers STATIC src/third_party.cpp)
target_include_directories(bytee_render_gltf_readers SYSTEM PUBLIC ${reader_dirs})
target_compile_features(bytee_render_gltf_readers PRIVATE cxx_std_23)
set_target_properties(bytee_render_gltf_readers PROPERTIES CXX_EXTENSIONS OFF)

add_library(bytee_render_gltf STATIC
    src/gltf_check.cpp
    src/gltf_file.cpp
    src/gltf_image.cpp
    src/gltf_material.cpp
    src/gltf_mesh.cpp
    src/model.cpp
)
add_library(bytee::render_gltf ALIAS bytee_render_gltf)
target_include_directories(bytee_render_gltf PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(bytee_render_gltf PUBLIC cxx_std_23)
target_link_libraries(bytee_render_gltf PUBLIC bytee::render PRIVATE bytee_render_gltf_readers)
bytee_render_configure_target(bytee_render_gltf)
