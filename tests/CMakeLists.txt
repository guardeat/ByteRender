bytee_render_fetch_doctest()

# One ctest entry per test file (doctest's source file filter), so ctest reports and runs them separately. LABELS gpu:
# needs a GPU (ctest -LE gpu skips them).
function(bytee_render_add_test_executable name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "LABELS" "SOURCES;LIBRARIES")
    add_executable(${name} main.cpp ${arg_SOURCES})
    target_link_libraries(${name} PRIVATE bytee_render_doctest ${arg_LIBRARIES})
    bytee_render_configure_target(${name})
    foreach(source IN LISTS arg_SOURCES)
        get_filename_component(stem "${source}" NAME_WE)
        get_filename_component(file "${source}" NAME) # alone: compilers write the directories with / or \\
        add_test(NAME ${name}.${stem} COMMAND ${name} "--source-file=*${file}")
        # A filter that selects nothing would pass silently.
        set_tests_properties(${name}.${stem} PROPERTIES
            FAIL_REGULAR_EXPRESSION "test cases: +0 [|]"
            LABELS "${arg_LABELS}"
        )
    endforeach()
endfunction()

# Plain data and functions: no GPU.
bytee_render_add_test_executable(bytee_render_tests
    SOURCES
        test_camera.cpp
        test_cascades.cpp
        test_color.cpp
        test_culling.cpp
        test_dds.cpp
        test_draw_list.cpp
        test_light_grid.cpp
        test_light_shadows.cpp
        test_mesh.cpp
        test_range_allocator.cpp
        test_retire_queue.cpp
        test_skinning.cpp
        test_sky_cube.cpp
        test_static_group.cpp
    LIBRARIES bytee::render
)
target_include_directories(bytee_render_tests PRIVATE "${PROJECT_SOURCE_DIR}/modules/render/src") # its internals

# ByteGPU's test helpers, "support/...". SYSTEM: its warnings are its own.
add_library(bytee_render_gpu_test_support INTERFACE)
target_include_directories(bytee_render_gpu_test_support SYSTEM INTERFACE "${bytegpu_dir}/tests")

# What is drawn, without a window. "support/..." are ByteGPU's test helpers: the device fixture, which fails a test on
# any warning of the validation layer, and image comparison.
bytee_render_add_test_executable(bytee_render_image_tests
    SOURCES
        image/test_alpha.cpp
        image/test_ambient_occlusion.cpp
        image/test_antialiasing.cpp
        image/test_bloom.cpp
        image/test_capture.cpp
        image/test_color_output.cpp
        image/test_compressed_textures.cpp
        image/test_effects.cpp
        image/test_explain.cpp
        image/test_light_shadows.cpp
        image/test_lights.cpp
        image/test_lines.cpp
        image/test_materials.cpp
        image/test_moving_vertices.cpp
        image/test_objects.cpp
        image/test_shadows.cpp
        image/test_skinning.cpp
        image/test_sky.cpp
        image/test_static_groups.cpp
        image/test_surfaces.cpp
        image/test_threads.cpp
    LIBRARIES bytee::render
    LABELS gpu
)
target_link_libraries(bytee_render_image_tests PRIVATE bytee_render_gpu_test_support)
target_include_directories(bytee_render_image_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
bytee_add_shaders(bytee_render_image_tests NAMESPACE bytee::render::tests::shaders
    SOURCES shaders/filter.frag shaders/fullscreen.vert shaders/solid.frag
)
set(surface_namespace NAMESPACE bytee::render::tests::surfaces)
bytee_render_add_surface(bytee_render_image_tests paint FUNCTION shaders/paint.glsl ${surface_namespace})
bytee_render_add_surface(bytee_render_image_tests halves FUNCTION shaders/halves.glsl ${surface_namespace})
bytee_render_add_surface(bytee_render_image_tests shift VERTEX_FUNCTION shaders/shift.glsl ${surface_namespace})
bytee_render_add_surface(bytee_render_image_tests painted_shift
    FUNCTION shaders/paint.glsl VERTEX_FUNCTION shaders/shift.glsl ${surface_namespace}
)

if(TARGET bytee::render_gltf)
    # Files and meshes as they are read: no GPU.
    bytee_render_add_test_executable(bytee_render_gltf_reader_tests
        SOURCES gltf/test_gltf_file.cpp gltf/test_gltf_mesh.cpp
        LIBRARIES bytee::render_gltf bytee_render_gltf_readers
    )
    target_include_directories(bytee_render_gltf_reader_tests PRIVATE "${PROJECT_SOURCE_DIR}/modules/gltf/src")

    # Whole models, loaded and drawn.
    bytee_render_add_test_executable(bytee_render_gltf_tests
        SOURCES gltf/test_changed_files.cpp gltf/test_model.cpp
        LIBRARIES bytee::render_gltf
        LABELS gpu
    )
    target_include_directories(bytee_render_gltf_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/image")
    target_link_libraries(bytee_render_gltf_tests PRIVATE bytee_render_gpu_test_support)
endif()

# Zero-allocation tests replace the global operator new (allocation/counting_allocator.cpp), so they are a program of
# their own.
bytee_render_add_test_executable(bytee_render_allocation_tests
    SOURCES allocation/test_draw_allocations.cpp
    LIBRARIES bytee::render
    LABELS gpu
)
target_sources(bytee_render_allocation_tests PRIVATE allocation/counting_allocator.cpp)
target_include_directories(bytee_render_allocation_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(bytee_render_allocation_tests PRIVATE bytee_render_gpu_test_support)

# The benchmark runs as a test in quick mode: judged by its exit code only.
if(TARGET bytee_render_benchmarks)
    add_test(NAME bytee_render_benchmarks.quick COMMAND bytee_render_benchmarks --quick)
    set_tests_properties(bytee_render_benchmarks.quick PROPERTIES LABELS "gpu;benchmark")
endif()
