# Surfaces: materials with a GLSL function of the program's own (docs/architecture.md, section 13).
#
#   bytee_render_add_surface(my_game water FUNCTION shaders/water.glsl [NAMESPACE my_surfaces])
#   #include "water.surface.hpp"   ->   surfaces::water   (a bytee::render::Surface)
#
# modules/render/shaders/surface.glsl says what the file contains. Paths are relative to the calling CMakeLists.txt. Pass
# a NAMESPACE (default: surfaces) when targets with surfaces of the same name are linked together.

set(BYTEE_RENDER_SURFACE_TEMPLATES "${CMAKE_CURRENT_LIST_DIR}" CACHE INTERNAL "")

function(bytee_render_add_surface target name)
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "FUNCTION;NAMESPACE" "")
    if(NOT arg_FUNCTION OR arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "bytee_render_add_surface(<target> <name> FUNCTION <file> [NAMESPACE <namespace>])")
    endif()
    if(NOT arg_NAMESPACE)
        set(arg_NAMESPACE surfaces)
    endif()
    set(templates "${BYTEE_RENDER_SURFACE_TEMPLATES}")
    set(output_dir "${CMAKE_CURRENT_BINARY_DIR}/${target}_surfaces")

    # glslang looks for includes relative to the including file only, so no absolute path.
    get_filename_component(function_file "${arg_FUNCTION}" ABSOLUTE)
    file(RELATIVE_PATH function_file "${output_dir}" "${function_file}")
    if(IS_ABSOLUTE "${function_file}")
        message(FATAL_ERROR "bytee_render_add_surface: '${arg_FUNCTION}' must be on the same drive as the build")
    endif()

    set(shaders)
    foreach(variant IN ITEMS opaque:OPAQUE masked:MASKED transparent:TRANSPARENT shadow:MASKED_SHADOW)
        string(REPLACE ":" ";" variant "${variant}")
        list(GET variant 0 suffix)
        list(GET variant 1 kind)
        set(shader "${output_dir}/${name}_${suffix}.frag")
        configure_file("${templates}/surface.frag.in" "${shader}" @ONLY)
        list(APPEND shaders "${shader}")
    endforeach()
    bytee_add_shaders(${target} NAMESPACE ${arg_NAMESPACE} INCLUDES "${templates}/../modules/render/shaders"
        SOURCES ${shaders}
    )
    configure_file("${templates}/surface.hpp.in" "${output_dir}/${name}.surface.hpp" @ONLY)
    target_include_directories(${target} PRIVATE "${output_dir}")
endfunction()
