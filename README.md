# ByteRender

The rendering library of the ByteEngine family in C++23: meshes, materials, lights and cameras, and how a frame is drawn
from them. It stands on [ByteGPU](https://github.com/guardeat/ByteGPU), which talks to the GPU, and
[ByteMath](https://github.com/guardeat/ByteMath).

**Status: being built**, one roadmap step at a time.

- Rules: [`CLAUDE.md`](CLAUDE.md)
- Design: [`docs/architecture.md`](docs/architecture.md)
- Plan: [`docs/roadmap.md`](docs/roadmap.md)

Looking for the RHI and the render graph that used to be here? That library is now called
[ByteGPU](https://github.com/guardeat/ByteGPU), with its whole history.

## Build
Needs a C++23 compiler, CMake 3.25+ and what ByteGPU needs ([its setup](https://github.com/guardeat/ByteGPU#setup)).
ByteGPU, ByteMath and (for the samples) BytePlatform are fetched; directories of those names next to this one are used
instead.

```sh
cmake --preset debug && cmake --build --preset debug && ctest --preset debug    # presets: debug release asan tsan
ctest --preset debug -LE gpu                                                    # without the tests that need a GPU
build/debug/bin/01_shapes                                                       # a sample; Escape ends it
build/debug/bin/01_shapes --screenshot shapes.ppm                               # without a window
```

Benchmarks: `build/release/bin/bytee_render_benchmarks`.

## License

MIT — see [LICENSE](LICENSE).
