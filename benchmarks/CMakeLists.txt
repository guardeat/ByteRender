# What drawing many objects costs the CPU (bytee_render_benchmarks [--quick | --threads N]); needs a GPU.
# tests/CMakeLists.txt registers it in ctest with --quick.
add_executable(bytee_render_benchmarks main.cpp scenes.cpp)
target_link_libraries(bytee_render_benchmarks PRIVATE bytee::render)
target_include_directories(bytee_render_benchmarks PRIVATE "${PROJECT_SOURCE_DIR}/tests")
bytee_render_configure_target(bytee_render_benchmarks)
