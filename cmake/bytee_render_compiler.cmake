# Compiler setup for ByteRender-owned targets (libraries, tests): language level, warnings, LTO,
# sanitizers, formatting.

include(CheckIPOSupported)

# Checked once per configure (each check compiles a test project).
if(BYTEE_RENDER_LTO)
    check_ipo_supported(RESULT bytee_render_ipo_supported OUTPUT bytee_render_ipo_output LANGUAGES CXX)
    if(NOT bytee_render_ipo_supported)
        message(FATAL_ERROR "BYTEE_RENDER_LTO=ON but LTO is not supported: ${bytee_render_ipo_output}")
    endif()
endif()

# C++23, warnings (as errors unless disabled) and LTO.
function(bytee_render_configure_target target)
    target_compile_features(${target} PRIVATE cxx_std_23)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)

    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus /Zc:preprocessor)
        file(TO_NATIVE_PATH "${PROJECT_SOURCE_DIR}/" source_prefix)
        target_compile_options(${target} PRIVATE "/d1trimfile:${source_prefix}")
        if(BYTEE_RENDER_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic
            -Wshadow -Wconversion -Wsign-conversion -Wdouble-promotion -Wcast-qual
            -Wnon-virtual-dtor -Woverloaded-virtual -Wold-style-cast
            -Wnull-dereference -Wimplicit-fallthrough -Wformat=2 -Wmisleading-indentation
        )
        # Fields a designated initializer leaves out take their defaults, on purpose.
        if(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
            target_compile_options(${target} PRIVATE -Wno-missing-field-initializers)
        endif()
        # GCC's null dereference analysis gives false alarms on core::Result (see ByteGPU's bytee_compiler.cmake);
        # Clang's stays on.
        if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
            target_compile_options(${target} PRIVATE -Wno-null-dereference)
        endif()
        # Source locations (asserts) show paths relative to the source tree, never absolute ones.
        target_compile_options(${target} PRIVATE "-fmacro-prefix-map=${PROJECT_SOURCE_DIR}/=")
        if(BYTEE_RENDER_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()

    if(BYTEE_RENDER_LTO)
        set_target_properties(${target} PROPERTIES
            INTERPROCEDURAL_OPTIMIZATION_RELEASE ON
            INTERPROCEDURAL_OPTIMIZATION_RELWITHDEBINFO ON
        )
    endif()
endfunction()

# Sanitizers apply to everything in a top-level build.
macro(bytee_render_enable_sanitizers)
    if(BYTEE_RENDER_SANITIZE STREQUAL "address")
        if(MSVC)
            # ASan is incompatible with run-time checks (/RTC1, in CMake's Debug flags) and incremental linking.
            string(REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
            add_compile_options(/fsanitize=address)
            add_link_options(/INCREMENTAL:NO)
        else()
            add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
            add_link_options(-fsanitize=address,undefined)
        endif()
    elseif(BYTEE_RENDER_SANITIZE STREQUAL "thread")
        if(MSVC)
            message(FATAL_ERROR "BYTEE_RENDER_SANITIZE=thread is not supported by MSVC")
        endif()
        add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
        add_link_options(-fsanitize=thread)
    endif()
endmacro()

# `format` rewrites all sources with clang-format; `format_check` fails if any file is not formatted.
function(bytee_render_add_format_targets)
    find_program(BYTEE_RENDER_CLANG_FORMAT clang-format)
    if(NOT BYTEE_RENDER_CLANG_FORMAT)
        return()
    endif()
    file(GLOB_RECURSE sources CONFIGURE_DEPENDS
        "${PROJECT_SOURCE_DIR}/modules/*.hpp" "${PROJECT_SOURCE_DIR}/modules/*.cpp"
        "${PROJECT_SOURCE_DIR}/benchmarks/*.hpp" "${PROJECT_SOURCE_DIR}/benchmarks/*.cpp"
        "${PROJECT_SOURCE_DIR}/samples/*.hpp" "${PROJECT_SOURCE_DIR}/samples/*.cpp"
        "${PROJECT_SOURCE_DIR}/tests/*.hpp" "${PROJECT_SOURCE_DIR}/tests/*.cpp"
    )
    add_custom_target(format
        COMMAND "${BYTEE_RENDER_CLANG_FORMAT}" -i ${sources}
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        COMMENT "Formatting sources with clang-format"
        VERBATIM
    )
    add_custom_target(format_check
        COMMAND "${BYTEE_RENDER_CLANG_FORMAT}" --dry-run --Werror ${sources}
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        COMMENT "Checking source formatting"
        VERBATIM
    )
endfunction()
