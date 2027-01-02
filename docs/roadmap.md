# ByteRender — Roadmap

One step per prompt. Each step: plan → implement → from-scratch build of every preset, tests, samples (zero noise) → one
commit. Features are validated by headless image tests first.

## Phase 1 — A picture, fast
- [x] **Step 0 — Rules & design.** `CLAUDE.md`, `docs/architecture.md`, `docs/roadmap.md`.
- [x] **Step 1 — Build system.** CMake, presets, ByteGPU and ByteMath from siblings or pinned, shaders, doctest, GPU
  test fixture, CI on Linux (lavapipe), macOS and Windows. In ByteGPU: `bytee_add_shaders` for other projects.
- [x] **Step 2 — First picture.** `Assets` (meshes), `Frame`, `Camera`, `Renderer`: unlit meshes with a tint. Shapes
  (box, sphere, plane). Sample `01_shapes` in a BytePlatform window.
- [x] **Step 3 — Materials and sun.** Metallic-roughness materials, textures with mips, sun, tone mapping.
- [x] **Step 4 — Many objects.** Culling, sorting, one draw per mesh; benchmark and zero-allocation test.
- [x] **Step 5 — Static groups.** Objects uploaded once, divided into regions; measured against Step 4's benchmark.
- [x] **Step 6 — Why is it not visible.** `explain()` and `report()`.

## Phase 2 — Looking good
- [x] **Step 7 — Skinning and lines.** Compute skinning, debug lines. Then ByteAnimation's samples drop their
  `ScenePass` (own commit there).
- [x] **Step 8 — Anti-aliasing.** MSAA in ByteGPU (own commit there), then here.
- [x] **Step 9 — Sun shadows.** Four stable cascades.
- [x] **Step 10 — Sky and ambient light.** Both from the sun's direction, or from a panorama.
- [x] **Step 11 — Many lights.** Point and spot lights in cells; GPU timestamps in ByteGPU (own commit there) to
  measure.
- [x] **Step 12 — Masked and transparent materials.** Two-sided ones, too.

## Phase 3 — Using it for real
- [x] **Step 13 — glTF.** `bytee::render_gltf`: whole models in one call.
- [x] **Step 14 — Captures.** `save_capture()`, `load_capture()`, a viewer sample.
- [x] **Step 15 — Several threads.** Loading while drawing, ids usable before their data has arrived, culling through
  the caller's `parallel_for`. TSan tests.

## Phase 4 — Places for the program's own
Nothing here is for one kind of game (architecture §13); water, shields or grass are samples.
- [x] **Step 16 — Effects.** The caller's passes between the scene and tone mapping, with the distance of everything.
  Sample `10_effects`: fog.
- [x] **Step 17 — Bloom.** Built in, one number on the camera, made of Step 16's parts.
- [x] **Step 18 — Surfaces.** Materials with a GLSL function of the program's own; lighting stays the library's.
  Sample `11_surfaces`: molten rock, a force field, something that dissolves.
- [x] **Step 19 — Moving vertices.** Surfaces may move the vertices of their meshes, shadows included. Sample
  `12_island`: a sea with things that float on it, a flag, grass.

## Phase 5 — More light, less memory
What is turned off costs nothing: measured against the version before.
- [x] **Step 20 — Shadows of point and spot lights.** Off unless a light asks for them, shared by all views. Sample
  `13_lamps`.
- [x] **Step 21 — Compressed textures.** BC formats in ByteGPU (own commit there), then `TextureDesc`, captures and DDS
  files.
- [x] **Step 22 — Ambient occlusion.** Built in, one number on the camera, like bloom. Sample `05_day`.

## Later (measure or need first)
- Shadow maps redrawn only where something moved
- Culling on the GPU, decals

Not here: levels of detail (the program chooses its meshes, as sample `12_island` does) and particles (a project of their
own).
