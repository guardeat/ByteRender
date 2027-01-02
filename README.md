# ByteRender

The rendering library of the ByteEngine family in C++23: meshes, materials, lights and cameras, and how a frame is drawn
from them. It stands on [ByteGPU](https://github.com/guardeat/ByteGPU), which talks to the GPU, and
[ByteMath](https://github.com/guardeat/ByteMath).

```cpp
core::Result<render::Renderer> renderer = render::create_renderer(device, {.target_format = swapchain.format()});
render::Assets& assets = renderer->assets();
const render::MeshId box = *assets.add_mesh(render::make_box({0.5f, 0.5f, 0.5f}));
const render::MaterialId gold =
    *assets.add_material({.base_color = render::srgb(0xFFC457), .metallic = 1.0f, .roughness = 0.3f});

// every frame
frame.clear();
frame.sun = render::Sun{};
frame.sky = render::Sky{};
frame.add({.mesh = box, .material = gold});
const core::Result<void> drawn =
    renderer->draw(graph, frame, {.camera = render::camera_looking_at({0, 2, 5}, {0, 0, 0}), .target = target});
```

- **A frame is plain data**: fill it on one thread, draw it on another, copy it, save it to a file and look at it later.
- **Good looks by default**: metallic-roughness materials, sun with shadows, a sky that lights the world, thousands of
  point and spot lights (with shadows where you want them), masked and transparent surfaces, anti-aliasing, ambient occlusion, bloom,
  tone mapping.
- **Fast**: objects of one mesh are one draw command, by themselves; 100,000 moving objects cost about 1.2 ms on one
  thread and half that on four, [measured](docs/architecture.md#6-drawing-much-with-little). Nothing is compiled while
  the game runs.
- **It can say why something is not on screen**: `render::explain(...)`.
- **Open where games differ**: your own effects between the scene and tone mapping, as ordinary passes; your own
  surfaces, a small GLSL function for what a material looks like, lit and shadowed like all others, and for how its
  vertices move: shields, lava, waves, flags, grass.
- Compressed textures (BC1, BC3, BC5, BC7) from DDS files.
- glTF models in one call (`bytee::render_gltf`), skinned characters, objects that never move, debug lines.

All steps of the roadmap are done. The API may still change.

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

Benchmarks: `build/release/bin/bytee_render_benchmarks [--threads N] [--quick]`; N counts the calling thread.

## License

MIT — see [LICENSE](LICENSE).
