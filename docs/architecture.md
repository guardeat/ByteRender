# ByteRender — Architecture

Status: **built** as described (see the roadmap). Change this document before changing a decision below.

## 1. Goals
- **Easy**: a lit, shadowed picture in about ten lines. Good defaults; everything else is one field away.
- **Honest**: when something is not on screen, the library can say why (§8).
- **Fast by construction**: work grows with what is *different* in a frame, not with how much is in it. No shader is
  ever compiled while the game runs.
- **Small**: one way to light, one way to draw. Few pipelines, few concepts.

Not goals: an ECS, a scene hierarchy, windows, asset files in the core library, ray tracing, global illumination, an
editor.

## 2. Example
```cpp
core::Result<render::Renderer> renderer = render::create_renderer(device, {.target_format = swapchain.format()});
render::Assets& assets = renderer->assets();
const render::MeshId box = *assets.add_mesh(render::make_box({0.5f, 0.5f, 0.5f}));
const render::MaterialId gold =
    *assets.add_material({.base_color = render::srgb(0xFFC457), .metallic = 1.0f, .roughness = 0.3f});

render::Frame frame;                                     // kept: its memory is reused
while (running) {
    frame.clear();
    frame.sun = render::Sun{.direction = {-0.4f, -1.0f, -0.3f}};
    frame.add({.mesh = box, .material = gold, .transform = {.translation = {0.0f, 1.0f, 0.0f}}});
    frame.add_light(render::PointLight{.position = {2.0f, 2.0f, 0.0f}, .range = 8.0f});

    if (!renderer->draw(graph, frame, {.camera = camera, .target = backbuffer})) { /* the device is lost, ... */ }
}
```

## 3. Layers

| Layer | Knows |
|---|---|
| ByteRuntime (`runtime_render`) | entities; fills a `Frame` from them |
| **ByteRender** | **how the world looks: meshes, materials, lights, cameras, culling, passes** |
| ByteGPU | how the GPU is told: device, resources, commands (`bytee::gpu`), render graph (`bytee::gpu::graph`) |
| ByteMath | vectors, matrices, transforms |

- The render graph stays in ByteGPU: it orders passes and places barriers, and knows neither meshes nor lights.
  ByteRender adds passes to the caller's graph, so an application can put its own before or after them (a UI, a compute
  job).
- `bytee::core` (ByteGPU) provides `Result`, `Logger` and `BYTEE_ASSERT`; ByteRender has none of its own.

## 4. Three objects

| Object | Is | Thread |
|---|---|---|
| `Assets` | what lives long: meshes, textures, materials, static groups. Named by ids (`MeshId`, ...) | any |
| `Frame` | what is seen now: objects, lights, sun, sky, debug lines. Plain data | whoever fills it |
| `Renderer` | the passes and pipelines; turns a `Frame` into passes of a graph | one at a time |

- `create_renderer()` makes the renderer, which owns its `Assets`. No global state.
- **Ids carry a generation.** A removed mesh leaves stale ids that draw nothing and are reported (§8), never another
  mesh. What was removed keeps its GPU memory until no draw can use it, so `remove()` is safe at any time. A material
  that loses a texture does without it; an object that loses its material is plain grey.
- A material can be changed (`set_material`) wherever it is used; meshes and textures are replaced by new ones.
- **Loading does not stop drawing.** Data is prepared and uploaded outside the lock that `draw()` takes, so any thread
  may load meanwhile. `reserve_mesh()` and `reserve_texture()` give ids that can be used at once, in objects and
  materials; `fill()` brings the data later. Until then the object is missing or the material does without its texture,
  and the report does not complain. Something removed before it was filled stays removed.
- **The frame is a value.** It holds ids and numbers, never pointers into the game's world: the game may change its
  world while the frame is drawn, on another thread. It can also be copied, saved and drawn again (§9).
- An object is `{mesh, material (none: plain grey), transform, tint, tag}`. The tag is 64 bits of the caller's (an
  `ecs::Entity` fits); reports name objects by it.
- The camera is not part of the frame: one frame can be drawn from several (`draw` takes a list of views: split screen,
  a map). Uploads and skinning happen once, culling once per view.
- **Static groups** are for what never moves. `assets.add_static_group(objects)` uploads them once; `frame.add(group)`
  shows them all. They are divided into regions, so what is out of view is skipped a region at a time; the rest is
  culled and drawn like any other object. No geometry is copied or merged, unlike classic static batching. A group that
  outlives one of its meshes or materials behaves as any other object: without the mesh nothing, without the material
  grey.
- Skinned objects bring their joint matrices (ByteAnimation's output) as a span; the frame copies them. They are culled
  by the pose, not by the mesh: how far each joint's vertices reach is known from `add_mesh`.
- Lines are for debugging: over everything, one pixel wide, in exactly their color.

## 5. How a frame is drawn
```
frame ── upload ── skin (compute) ─┬─ per view: cull ── sort ── shadows ── color (MSAA, HDR) ── [effects] ── tone map ── target
                                   └─ one path from here on: skinned and static are the same
```

**Forward shading with clustered lights**, not deferred. One path for opaque and transparent, little memory traffic
(Apple's tile-based GPUs, integrated GPUs), and it allows MSAA. A pixel only looks at the lights near it: the picture is
divided into 16 x 9 tiles with one bit per light, the distance into 128 slices that know their first and last light
(lights are sorted by distance). No lists per cell, so nothing can overflow. Built on the CPU per view, for up to 1024
lights in it (the nearest; the report counts the rest), from any number in the frame.

**MSAA, no temporal anti-aliasing.** Sharp pictures without ghosting, and the renderer never needs last frame's data.
Every sample is tone mapped before they are averaged, so edges against the sun are as smooth as others. Highlights,
which MSAA does not help, are widened by how fast the surface's normal changes within a pixel.

**Skinning runs once per frame, in compute**, into a buffer all passes read, and only for characters some view shows.
Four shadow cascades and the color pass would otherwise skin five times, and every pipeline would exist twice.

**All pipelines are made by `create_renderer()`.** A material is numbers in a buffer, not a shader: there are no
variants to compile later, so the game never stutters over a new material. Pipelines differ only where the GPU demands
it: opaque, masked, transparent, each showing fronts, backs (mirrored objects) or both; depth only, for the sun and for
lights; sky; lines; tone mapping.

**Three alpha modes.** *Masked* surfaces (leaves, fences) are there or not, need no sorting, throw shadows with holes,
and get smooth edges from MSAA (alpha to coverage). *Transparent* ones are drawn last, each view's from the farthest to
the nearest object, neighbors of the same mesh in one draw; they throw no shadow. Sorting is per object: panes that
cross each other show in one order. What opacity 0 hides completely is not drawn at all. A static group asks its
materials every frame, so `set_material()` may change the alpha mode of what is already in it.

## 6. Drawing much with little
- **One draw per distinct mesh, not per object** (instancing, always on). The material is part of the instance, not of
  the draw: a thousand boxes in a thousand materials are one draw call.
- **48 bytes per instance**: the transform as ByteMath has it (translation, rotation, scale: 40 bytes), a material index
  and a tint. No matrices are built or uploaded; the vertex shader applies the transform.
- **An object is sent once, however many views show it.** What a view shows is a list of places among the instances, 4
  bytes each: another camera or a shadow cascade costs little. Objects no view shows are not sent at all.
- Ids are looked up once per frame; every view then works on 36 bytes per object.
- **Positions apart from everything else** (12 bytes; normal, tangent and UV: 16 more). Shadows and depth read positions
  only.
- All meshes share large vertex and index buffers: nothing is rebound between draws.
- **Culling** tests bounding spheres in one linear pass per view, on the CPU. Objects that would cover less than a pixel
  are left out too, as are those whose shadow would be smaller than a texel. The tests have no branches and run on
  several objects at once. The six maps of a point light first rule out together what the light does not reach.
- **Threads are the caller's**: `renderer.draw(graph, frame, view, jobs)` takes anything with ByteRuntime's
  `parallel_for`, and spreads looking up, culling and sorting over it. Without one, everything runs on the calling
  thread. The picture and the report are the same with any number of threads (tested).
- No allocation per frame once sizes have settled (tested, with threads too).
- Culling on the GPU needs indirect draws in ByteGPU, which Metal supports poorly through MoltenVK. It is added only if
  the benchmark shows the CPU pass to be the limit.

Measured (`bytee_render_benchmarks [--threads N]`, Apple M5 Pro): `draw()` with the sun's four shadow maps, about a
tenth of the objects in view; the calling thread is one of the threads. Target: 100,000 moving objects in about 1 ms.

| Objects, of 100 meshes | 1 thread | 4 threads | 8 threads |
|---|---|---|---|
| 10,000 moving | 0.12 ms | 0.09 ms | 0.13 ms |
| 100,000 moving | 1.2 ms | 0.62 ms | 0.55 ms |
| 100,000 moving, 10,000 lights | 1.3 ms | 0.68 ms | 0.63 ms |
| 100,000 static | 0.32 ms | 0.23 ms | 0.22 ms |
| 1,000,000 static | 2.9 ms | 1.6 ms | 1.4 ms |

Four point lights with shadows in the middle of 100,000 moving objects add about 0.3 ms on one thread, and as much on the
GPU; lights without shadows cost what they did before there were any (measured). Filling the frame with 100,000 objects takes 0.2 ms more, recording the draw commands 0.01 ms. The GPU needs 0.7 to 0.9
ms for the picture (1920 x 1080, 4 samples per pixel).

## 7. Looking good by default
- Metallic-roughness materials, as in glTF. Colors in the API are linear; `srgb(0xFFC457)` converts.
- **The sky lights the world** (`frame.sky = Sky{}`): it is computed from the sun, and the ambient light is measured
  from the sky, once per frame on the GPU. Move the sun, and sky, ambient light, reflections and shadows follow; the
  sunlight itself passes through the same air, reddens towards evening and ends at the horizon. The sky is one function
  in one shader file: what is seen, what is mirrored and what lights the world cannot disagree.
- An HDR panorama can take the computed sky's place (`Assets::add_sky_texture`). It is turned into a cube texture, and
  its ambient light is measured by the same shader.
- Light intensity 1 means: a white surface facing the light appears white. No lumen or lux to look up.
- **The sun casts shadows without being asked**, as far as `Sun::shadow_distance` (0: none). Four shadow maps per view,
  each for a slice of what the camera sees, the nearest the sharpest, fading into each other. Each covers a sphere
  around its slice and moves in whole texels, so shadow edges do not crawl when the camera moves. What is out of the
  picture still throws its shadow into it.
- **Point and spot lights cast shadows where asked to** (`casts_shadows`, off by default, because those are not free). A
  spot light has one shadow map, a point light six around it. The maps depend on no camera, so they are drawn once per
  frame for all views. `RendererDesc::max_light_shadow_maps` bounds them; the nearest lights come first, and the report
  says how many had to go without. Nothing nearer than `shadow_start` throws a shadow: lamps have glass.
- Without a sky, the background color takes its place: it is seen, and it is the ambient light.
- HDR inside, tone mapped at the end: colors up to 0.8 come out unchanged, brighter ones approach white. Exposure is one
  number of the camera.
- **Compressed textures** (`TextureDesc::format`: BC1, BC3, BC5, BC7) take a quarter to an eighth of the memory and are
  read faster. They come compressed, mips included: `read_dds()` describes what texture tools write, without copying. The
  library compresses nothing itself, because a good job takes seconds per texture. BC because every desktop GPU has it,
  Apple's too, so a game needs one set of files. Normal maps of two channels (BC5) work like others.
- Tangents (for normal maps) are computed when a mesh does not bring any.

**Models from glTF** (`bytee::render_gltf`, optional, on cgltf and stb_image):
```cpp
const auto model = render::gltf::load_model(assets, "lantern.glb");   // or an error, and nothing was added
render::gltf::add_model(frame, *model, placement);
```
A model is plain data: parts (mesh, material, transform), skins, a box around it, and what of the file the renderer does
not have (`left_out`): nothing is dropped silently. Extensions a file demands and we do not know, and meshes stored in a
way we do not read, are an error. Skinned parts are shown in their rest pose; to animate them, give their joint matrices
to `Frame::add`. A transform that would shear, which `math::Transform` cannot express, is applied to the vertices
instead.

## 8. Why is it not visible?
The most common question in graphics gets an answer:
```cpp
render::explain(assets, frame, camera, picture_size, tag);
// Visible / NotInFrame / UnknownMesh / LoadingMesh / InvalidTransform /
// FullyTransparent / WrongJointCount / BehindCamera / OutsideView / SmallerThanPixel
renderer->report(); // per view: objects, draw calls, triangles; what was wrong, and with which tag first
```
`explain()` is a pure function of plain data: it costs nothing until it is called, and uses the very functions the
renderer culls with, so it cannot disagree with the picture. It does not know about objects hidden behind others. The
report counts problems (unknown ids, transforms with NaN, too many lights); the library never logs per frame.

## 9. A frame in a file
Because a frame is data, `save_capture()` can write it with the meshes, textures and materials it uses. A wrong or slow
picture becomes a file: opened in a viewer, attached to a bug report, or drawn again by a test. It is also how the
benchmarks get realistic frames.
```cpp
render::save_capture("wrong.capture", assets, frame, views);      // from the running game
const auto capture = render::load_capture(assets, "wrong.capture");   // elsewhere: capture->frame, capture->views
```
The file holds what the GPU has, not what was once given to `Assets`, so the frame looks exactly the same (tested pixel
by pixel, in another renderer). Effects are code, so they are not in it; surfaces are named, and the renderer that loads
it must have them. Reading and writing go through one description of the format. It is a tool's format:
each version of the library reads only its own. Broken files are refused (tested by cutting and changing them).

## 10. What ByteGPU needs first
Each its own commit there, made in the step that needs it.

| Addition | For |
|---|---|
| `bytee_add_shaders` callable from other projects | Step 1 (done) |
| Multisampled textures whose samples shaders can read, alpha to coverage | Step 8 (done) |
| GPU timestamps: the render graph measures its passes | Step 11 (done) |
| Block compressed textures (BC1, BC3, BC5, BC7) | Step 21 (done) |

**Known limit:** on macOS ByteGPU can have about 1200 textures at once (MoltenVK). Enough to start; `add_texture` fails
cleanly beyond it. Texture arrays are the way out if a game gets there.

## 11. Layout
```
modules/render/    bytee::render: include/bytee/render/*.hpp, src/, shaders/
modules/gltf/      bytee::render_gltf (optional): meshes, materials, textures from glTF files into Assets
tests/  benchmarks/  samples/  docs/
```

## 12. Testing
- Image tests without a window, checking properties (this pixel is lit, that one in shadow, the two halves are equal),
  so they hold on every driver; CI runs them on lavapipe.
- Batching, sorting, culling and light cells are functions on plain data, tested without a GPU, culling against a naive
  model.
- The GPU fixture and image comparison are ByteGPU's own test helpers (`tests/support`), compiled from its source tree.
- The same frame drawn twice gives the same image.
- Zero-allocation test for `Frame` and `draw()`; benchmark for many objects.

## 13. Where programs add their own
A renderer that fits every game has no water, no force fields and no grass: it has places for them. There are three, and
no more, so that light, shadows, sorting and culling stay the library's work and keep fitting together. Whoever needs
another pipeline altogether adds passes to the graph, with ByteGPU.

**Effects** (`View::effects`) change the light between the scene and tone mapping: fog, color grading, outlines. An
effect is any object with `add_passes(graph, scene)`: it gets the light and how far everything is, adds ordinary passes
of the render graph, and returns the new light. The distance is in world units, not a depth value, and
`camera_rays()` leads from it to places in the world. With effects, the samples of each pixel are averaged before them
instead of in tone mapping; they are averaged as they will look, so edges stay the same (tested). Without effects, none
of this costs anything.

**Bloom** (`Camera::bloom`) is built in, because nearly everyone wants it and a good one is work. Inside, it is an
effect, after the program's own. It scatters light instead of adding some: there is no threshold to tune, and even
surfaces stay exactly as they are, however strong it is (tested).

**Ambient occlusion** (`Camera::ambient_occlusion`, `occlusion_radius`) is built in too, and comes before the program's
effects, because fog lies over it. It looks in the picture for what stands around each place and takes the light that
does not arrive. Only the light from around is darkened, never that of the sun and of lamps: the scene pass leaves in
the light's alpha which part came straight, which costs nothing. What the picture does not show, it cannot know: things
behind others and beyond its edge do not darken. Masked surfaces darken others but are not darkened: their alpha has
other work. It is computed for every fourth pixel and brought together along surfaces: about 0.65 ms at 1920 x 1080 on
the Mac it was made on. Flat surfaces stay as they are from every side (tested).

**Surfaces** (`RendererDesc::surfaces`, `MaterialDesc::surface`) are functions in GLSL that decide what a material looks
like at each place: color, roughness, normal, glow, opacity. The function gets the surface as the material describes it
and changes what should be different, with the material's textures, four vectors of its own numbers, and the frame's
time. Light, shadows and reflections are then added as for any other material, and a masked surface throws the shadow of
what is there.

```glsl
// shield.glsl
void make_surface(SurfacePoint point, inout Surface surface) {
    const float edge = 1.0 - dot(point.normal, point.to_camera);
    surface.emissive = point.material.parameters[0].rgb;
    surface.opacity = edge * edge;
}
```
```cmake
bytee_render_add_surface(my_game shield FUNCTION shield.glsl)
```
```cpp
#include "shield.surface.hpp"

const std::array mine{surfaces::shield};
auto renderer = render::create_renderer(device, {.target_format = format, .surfaces = mine});
auto material = renderer->assets().add_material({.alpha_mode = render::AlphaMode::Transparent,
                                                 .surface = surfaces::shield,
                                                 .parameters = {{{0.2f, 0.7f, 1.0f, 0.0f}}}});
```
`create_renderer()` makes their pipelines, nine per surface and twelve for shadows, so the rule "no pipeline later" holds.
A surface is named by what it is called, so a material from a file can name it, too (`SurfaceId{"shield"}`), and
captures do.

**Moving vertices**: a surface may also have a function for where each vertex goes: waves, flags, grass in the wind,
engines that shiver. Either function can be left out; both read the same parameters and the same time.

```glsl
void move_vertex(MeshVertex mesh, inout Vertex vertex) { // vertex: in the world, where the object's transform puts it
    vertex.position.y += 0.2 * sin(vertex.position.x + mesh.time);
}
```
```cmake
bytee_render_add_surface(my_game sea FUNCTION sea.glsl VERTEX_FUNCTION sea_vertex.glsl)
```
```cpp
assets.add_material({.surface = surfaces::sea, .max_offset = 0.2f});
```
The same function moves the shadow. `max_offset` says how far vertices go at most: objects count as so much larger when
it is decided what is in view. It is a limit, not a promise: the shader holds vertices back at it, so nothing ever
vanishes because a function went farther than was said. Forgetting it is an error, not a picture without waves. A mesh
bends only where it has vertices: `make_plane(size, cells)`.

What the CPU must know of it (the height of a wave under a boat) it computes itself, with the same formula; sample
`12_island` does.
