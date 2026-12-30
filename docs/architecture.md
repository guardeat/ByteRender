# ByteRender — Architecture

Status: **scope only.** What is written here is agreed; the design itself and the roadmap come next. Change this document
before changing a decision below.

## 1. What it is
- Draws a world made of meshes, materials, lights and cameras.
- Knows no ECS, no scene hierarchy, no window and no game: those hand it what to draw.
- Never requires a window: whatever it draws can be drawn into a texture and tested as an image.

## 2. Layers

| Layer | Knows |
|---|---|
| ByteScene (planned) | what is in the world: entities, hierarchy, transforms |
| **ByteRender** | **how the world looks: meshes, materials, lights, cameras, culling, passes** |
| ByteGPU | how the GPU is told: device, resources, commands (`bytee::gpu`), render graph (`bytee::gpu::graph`) |
| ByteMath | vectors, matrices, transforms |

- The render graph stays in ByteGPU: it orders passes and places barriers, and knows neither meshes nor lights. ByteRender
  adds passes to a graph; applications can add their own (a UI, a compute job).
- ByteScene's bridge to ByteRender belongs to ByteScene, as an optional module. ByteRender never depends on it.

## 3. The frame is data
What to draw is handed over as a **frame snapshot**: plain data for one frame (the objects, lights and the camera), not
references into a living world. The game can then change its world while the frame is drawn, which is what allows
rendering on a thread of its own later.

## 4. First user
ByteAnimation's samples draw their characters with a hand-written `ScenePass`. ByteRender is to replace it, so it needs
skinned meshes.

## Open
Everything else: resources and their ids, the material model, which passes there are, shadows, the snapshot's exact form.
