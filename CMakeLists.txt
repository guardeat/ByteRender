cmake_minimum_required(VERSION 3.25)

# std::format needs macOS 13.3+ (libc++ availability). Must be set before project().
if(NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "13.3" CACHE STRING "Minimum macOS version")
endif()

project(ByteRender
    VERSION 0.1.0
    DESCRIPTION "Meshes, materials, lights and cameras (ByteEngine)"
    LANGUAGES CXX
)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(bytee_render_options)
if(APPLE AND BYTEE_RENDER_BUILD_SAMPLES)
    enable_language(OBJCXX) # BytePlatform's macOS part; languages are enabled at top level
endif()
include(bytee_render_compiler)
include(bytee_render_dependencies)
include(bytee_render_surfaces)

if(PROJECT_IS_TOP_LEVEL)
    if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
        set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
    endif()
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
    bytee_render_enable_sanitizers()
    bytee_render_add_format_targets()
endif()

bytee_render_add_bytemath()
bytee_render_add_bytegpu(bytegpu_dir)

add_subdirectory(modules/render)
if(BYTEE_RENDER_BUILD_GLTF)
    add_subdirectory(modules/gltf)
endif()

if(BYTEE_RENDER_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()

if(BYTEE_RENDER_BUILD_SAMPLES)
    add_subdirectory(samples)
endif()

if(BYTEE_RENDER_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
