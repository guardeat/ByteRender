# Surfaces: materials with GLSL functions of the program's own (docs/architecture.md, section 13).
#
#   bytee_render_add_surface(my_game water FUNCTION shaders/water.glsl VERTEX_FUNCTION shaders/waves.glsl)
#   #include "water.surface.hpp"   ->   surfaces::water   (a bytee::render::Surface)
#
# FUNCTION decides what the material looks like, VERTEX_FUNCTION moves the vertices of its meshes; one of them is
# enough.
# modules/render/shaders/surface.glsl and surface_vertex.glsl say what the files contain. Paths are relative to the
# calling CMakeLists.txt. Pass a NAMESPACE (default: surfaces) when targets with surfaces of the same name are linked
# together.

set(BYTEE_RENDER_SURFACE_TEMPLATES "${CMAKE_CURRENT_LIST_DIR}" CACHE INTERNAL "")

# glslang looks for includes relative to the including file only, so it gets no absolute path.
function(bytee_render_relative_include out_path file directory)
    get_filename_component(file "${file}" ABSOLUTE)
    file(RELATIVE_PATH path "${directory}" "${file}")
    if(IS_ABSOLUTE "${path}")
        message(FATAL_ERROR "bytee_render_add_surface: '${file}' must be on the same drive as the build")
    endif()
    set(${out_path} "${path}" PARENT_SCOPE)
endfunction()

function(bytee_render_add_surface target name)
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "FUNCTION;VERTEX_FUNCTION;NAMESPACE" "")
    if(arg_UNPARSED_ARGUMENTS OR NOT (arg_FUNCTION OR arg_VERTEX_FUNCTION))
        message(FATAL_ERROR
            "bytee_render_add_surface(<target> <name> [FUNCTION <file>] [VERTEX_FUNCTION <file>] [NAMESPACE <name>])"
        )
    endif()
    string(MAKE_C_IDENTIFIER "${name}" identifier)
    if(NOT identifier STREQUAL name)
        message(FATAL_ERROR "bytee_render_add_surface: '${name}' is not a name C++ allows")
    endif()
    if(NOT arg_NAMESPACE)
        set(arg_NAMESPACE surfaces)
    endif()
    set(templates "${BYTEE_RENDER_SURFACE_TEMPLATES}")
    set(output_dir "${CMAKE_CURRENT_BINARY_DIR}/${target}_surfaces")
    set(shaders)

    set(own_surface)
    if(arg_FUNCTION)
        bytee_render_relative_include(function_file "${arg_FUNCTION}" "${output_dir}")
        set(own_surface "#define OWN_SURFACE\n#include \"${function_file}\"")
    endif()
    foreach(kind IN ITEMS OPAQUE MASKED TRANSPARENT SHADOW)
        string(TOLOWER "${kind}" suffix)
        set(shader "${output_dir}/${name}_${suffix}.frag")
        configure_file("${templates}/surface.frag.in" "${shader}" @ONLY)
        list(APPEND shaders "${shader}")
    endforeach()

    set(vertex_shaders)
    if(arg_VERTEX_FUNCTION)
        bytee_render_relative_include(vertex_function_file "${arg_VERTEX_FUNCTION}" "${output_dir}")
        foreach(kind IN ITEMS ALL_ATTRIBUTES ONLY_POSITION)
            string(TOLOWER "${kind}" suffix)
            set(shader "${output_dir}/${name}_${suffix}.vert")
            configure_file("${templates}/surface.vert.in" "${shader}" @ONLY)
            list(APPEND shaders "${shader}")
        endforeach()
        string(APPEND vertex_shaders "    .vertex = ${name}_all_attributes_vert,\n")
        string(APPEND vertex_shaders "    .shadow_vertex = ${name}_only_position_vert,\n")
    endif()

    bytee_add_shaders(${target} NAMESPACE ${arg_NAMESPACE} INCLUDES "${templates}/../modules/render/shaders"
        SOURCES ${shaders}
    )
    set(includes)
    foreach(shader IN LISTS shaders)
        get_filename_component(file_name "${shader}" NAME)
        string(APPEND includes "#include \"${file_name}.hpp\"\n")
    endforeach()
    configure_file("${templates}/surface.hpp.in" "${output_dir}/${name}.surface.hpp" @ONLY)
    target_include_directories(${target} PRIVATE "${output_dir}")
endfunction()
