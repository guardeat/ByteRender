# What drawing many objects costs the CPU (bytee_render_benchmarks [--quick]); needs a GPU. tests/CMakeLists.txt registers
# it in ctest with --quick.
add_executable(bytee_render_benchmarks main.cpp scenes.cpp)
target_link_libraries(bytee_render_benchmarks PRIVATE bytee::render)
bytee_render_configure_target(bytee_render_benchmarks)
