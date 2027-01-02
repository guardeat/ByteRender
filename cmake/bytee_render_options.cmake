# User-facing build options. Asserts, error locations and the log level are ByteGPU's (BYTEE_ASSERTS, ...).

option(BYTEE_RENDER_WARNINGS_AS_ERRORS "Treat warnings as errors in ByteRender targets" ON)
option(BYTEE_RENDER_LTO "Link-time optimization for Release and RelWithDebInfo builds" ${PROJECT_IS_TOP_LEVEL})
option(BYTEE_RENDER_BUILD_GLTF "Build bytee::render_gltf (fetches cgltf and stb)" ${PROJECT_IS_TOP_LEVEL})
option(BYTEE_RENDER_BUILD_SAMPLES "Build ByteRender samples (they need BytePlatform)" ${PROJECT_IS_TOP_LEVEL})
option(BYTEE_RENDER_BUILD_BENCHMARKS "Build ByteRender benchmarks" ${PROJECT_IS_TOP_LEVEL})
option(BYTEE_RENDER_BUILD_TESTS "Build ByteRender tests" ${PROJECT_IS_TOP_LEVEL})

set(BYTEE_RENDER_SANITIZE "" CACHE STRING "Sanitizer for top-level builds: address (ASan+UBSan) or thread (TSan)")
set_property(CACHE BYTEE_RENDER_SANITIZE PROPERTY STRINGS "" address thread)
if(NOT BYTEE_RENDER_SANITIZE MATCHES "^(|address|thread)$")
    message(FATAL_ERROR "BYTEE_RENDER_SANITIZE='${BYTEE_RENDER_SANITIZE}' is invalid. Valid values: address, thread")
endif()

# <variable>: the source directory of a ByteEngine library; the sibling directory when there is one.
function(bytee_render_library_dir_option variable library)
    set(sibling "${PROJECT_SOURCE_DIR}/../${library}")
    if(NOT EXISTS "${sibling}/CMakeLists.txt")
        set(sibling "")
    endif()
    set(${variable} "${sibling}" CACHE PATH "${library} source directory; empty: fetch the pinned version")
endfunction()

bytee_render_library_dir_option(BYTEE_RENDER_BYTEMATH_DIR ByteMath)
bytee_render_library_dir_option(BYTEE_RENDER_BYTEGPU_DIR ByteGPU)
bytee_render_library_dir_option(BYTEE_RENDER_BYTEPLATFORM_DIR BytePlatform) # samples only
