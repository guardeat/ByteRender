# Dependencies, pinned by SHA-256: ByteMath and ByteGPU; BytePlatform for samples, doctest for tests.

# Populate directly instead of through a sub-build, whose own cache records absolute paths: after the project directory
# is moved, `cmake --fresh` is then enough (CMake 3.30+; older versions need the build directory deleted).
if(POLICY CMP0168)
    cmake_policy(SET CMP0168 NEW)
endif()
include(FetchContent)

# The source directory of a ByteEngine library: `dir`, or the pinned commit when it is empty. The caller adds it by hand
# because FetchContent_Declare knows EXCLUDE_FROM_ALL only since CMake 3.28.
function(bytee_render_find_library out_dir library dir commit sha256)
    if(NOT dir)
        string(TOLOWER "${library}" name)
        FetchContent_Declare(${name}
            URL https://github.com/guardeat/${library}/archive/${commit}.tar.gz
            URL_HASH SHA256=${sha256}
            SOURCE_SUBDIR do-not-build
        )
        FetchContent_MakeAvailable(${name})
        set(dir "${${name}_SOURCE_DIR}")
    elseif(NOT EXISTS "${dir}/CMakeLists.txt")
        message(FATAL_ERROR "${library} not found in '${dir}'")
    endif()
    set(${out_dir} "${dir}" PARENT_SCOPE)
endfunction()

# ByteMath: header-only, unless the parent project already provides bytee::math.
function(bytee_render_add_bytemath)
    if(TARGET bytee::math)
        return()
    endif()
    bytee_render_find_library(source_dir ByteMath "${BYTEE_RENDER_BYTEMATH_DIR}"
        da0c4bc5ce6247b3a736b679a5076e192ec36e1d
        a1b3a8b280e2a25eb46ea9e1a62161cc94cd596616299362a92ca0ce54fef6cb)
    add_subdirectory("${source_dir}" "${PROJECT_BINARY_DIR}/_deps/bytemath" EXCLUDE_FROM_ALL)
endfunction()

# ByteGPU: the RHI and the render graph, unless the parent project already provides them. Sets <out_dir> to its source
# directory, whose test helpers our tests use.
function(bytee_render_add_bytegpu out_dir)
    if(TARGET bytee::gpu_graph)
        get_target_property(graph_dir bytee_gpu_graph SOURCE_DIR)
        set(${out_dir} "${graph_dir}/../.." PARENT_SCOPE)
        return()
    endif()
    bytee_render_find_library(source_dir ByteGPU "${BYTEE_RENDER_BYTEGPU_DIR}"
        d118869c886eafae70c35e05a1a1a10785cac10a
        9b66988fb04f0e1ff4ed71fea41d9f51f10f2de9512a29cc4fb64edf0ef7617d)
    add_subdirectory("${source_dir}" "${PROJECT_BINARY_DIR}/_deps/bytegpu" EXCLUDE_FROM_ALL)
    set(${out_dir} "${source_dir}" PARENT_SCOPE)
endfunction()

# BytePlatform on GLFW: windows and input of the samples. Sets <out_dir> to its source directory, whose sample helpers ours
# use.
function(bytee_render_add_byteplatform out_dir)
    bytee_render_find_library(source_dir BytePlatform "${BYTEE_RENDER_BYTEPLATFORM_DIR}"
        43c3a6053c83573679786725712263750e001b89
        4a6527e5e81c6e2bf22fc638e2461040c3941f6c78d0ae2d43a9399f38e6dae8)
    add_subdirectory("${source_dir}" "${PROJECT_BINARY_DIR}/_deps/byteplatform" EXCLUDE_FROM_ALL)
    set(${out_dir} "${source_dir}" PARENT_SCOPE)
endfunction()

# cgltf (glTF) and stb (PNG and JPEG): single headers, compiled in a target of their own without our warning flags.
function(bytee_render_fetch_gltf_readers)
    FetchContent_Declare(cgltf
        URL https://github.com/jkuhlmann/cgltf/archive/refs/tags/v1.15.tar.gz
        URL_HASH SHA256=84e352092e5cd6aab7f66de62ddb66beb5e6f18d412ca9d12950d7a55bfef25a
        SOURCE_SUBDIR do-not-build
    )
    FetchContent_Declare(stb
        URL https://github.com/nothings/stb/archive/21866938dc8288aec83f31bb02e655a0d3847cd7.tar.gz
        URL_HASH SHA256=53acae7521c3456309e5ca44a738819040e2c458b1a8e808d2950abbea5e146c
        SOURCE_SUBDIR do-not-build
    )
    FetchContent_MakeAvailable(cgltf stb)
    add_library(bytee_render_gltf_readers STATIC "${PROJECT_SOURCE_DIR}/modules/gltf/src/third_party.cpp")
    target_include_directories(bytee_render_gltf_readers SYSTEM PUBLIC "${cgltf_SOURCE_DIR}" "${stb_SOURCE_DIR}")
    target_compile_features(bytee_render_gltf_readers PRIVATE cxx_std_23)
    set_target_properties(bytee_render_gltf_readers PROPERTIES CXX_EXTENSIONS OFF)
endfunction()

# A model for the sample, from Khronos' glTF-Sample-Assets: Lantern (CC0). Downloaded into the build directory once.
# Sets <out_path>.
function(bytee_render_fetch_sample_model out_path)
    FetchContent_Declare(bytee_render_lantern
        URL https://raw.githubusercontent.com/KhronosGroup/glTF-Sample-Assets/e124e8d8d7330a5372bc2b4d00d39a4a9d7997ea/Models/Lantern/glTF-Binary/Lantern.glb
        URL_HASH SHA256=a79458c4b02d695187a952f23a63b8bf278e7bc3d316a3c2a314f2d6974181f1
        DOWNLOAD_NO_EXTRACT TRUE
        SOURCE_SUBDIR do-not-build
    )
    FetchContent_MakeAvailable(bytee_render_lantern)
    set(${out_path} "${bytee_render_lantern_SOURCE_DIR}/Lantern.glb" PARENT_SCOPE)
endfunction()

# doctest: header-only test framework; its own CMake is not used.
function(bytee_render_fetch_doctest)
    FetchContent_Declare(doctest
        URL https://github.com/doctest/doctest/archive/refs/tags/v2.4.12.tar.gz
        URL_HASH SHA256=73381c7aa4dee704bd935609668cf41880ea7f19fa0504a200e13b74999c2d70
        SOURCE_SUBDIR do-not-build
    )
    FetchContent_MakeAvailable(doctest)
    add_library(bytee_render_doctest INTERFACE)
    target_include_directories(bytee_render_doctest SYSTEM INTERFACE "${doctest_SOURCE_DIR}")
    # doctest only declares std::ostream by default, which MSVC's standard library does not get along with.
    target_compile_definitions(bytee_render_doctest INTERFACE DOCTEST_CONFIG_USE_STD_HEADERS)
endfunction()
