# ByteRender — Project Rules

ByteRender is the rendering library of the ByteEngine family in C++23 (namespace `bytee::render`): meshes, materials,
lights, cameras, and how a frame is drawn from them. It stands on ByteGPU (RHI and render graph) and ByteMath.
**Correctness, ease of use and performance — none optional.**

- Design: `docs/architecture.md`
- Plan: `docs/roadmap.md` (not written yet: agree on the design with the user first)

## Workflow
1. One roadmap step at a time. Never implement beyond the current step.
2. Plan the step before coding it; discuss design changes first, update `docs/architecture.md`, then implement.
3. Every step ends with a from-scratch build of **every preset**, tests passing, samples run, `format_check` clean —
   then **one commit**. Judge every stage by its **exit code**, not only by searching logs for warnings.
4. If a step reveals a problem with an earlier decision, stop and raise it — never silently work around it.

## Zero-noise policy (100% clean)
- Configure, build, link and tests produce **zero warnings**; samples and tests print nothing unintended (validation
  layer and driver included).
- Fix root causes. Suppressing a message is only acceptable when it is provably harmless, and is documented where done.

## Architecture rules (non-negotiable)
1. Layering: ByteMath, ByteGPU ← `bytee::render` ← user code. ByteGPU never learns about meshes, materials or lights.
2. **No graphics API types.** Everything goes through ByteGPU: no `Vk*` anywhere.
3. **No ECS, no scene hierarchy, no window, no game code.** What to draw arrives as plain data for one frame
   (architecture §3), never as references into a living world.
4. **No static classes, no singletons, no global mutable state.** Every object is an instance.
5. Rendering never requires a window: features are validated by headless image tests.
6. **No sentinel values, no parallel arrays where a struct fits**, strong ids instead of interchangeable integers.
7. No heap allocation, exceptions, RTTI, virtual calls or locks in per-draw work.

## Error handling
- The library never throws. Fallible operations return `core::Result<T>`; create errors with
  `core::make_error(ErrorCode::X, "message {}", args...)`.
- Programmer errors: `BYTEE_ASSERT(condition, "message {}", args...)` — on in Debug, compiled out otherwise.
- No `dynamic_cast` / `typeid`.

## Code style
- Types, classes, enums, concepts: `PascalCase` — `Mesh`, `MaterialDesc`, `AlphaMode::Opaque`
- Functions, variables: `snake_case` — `create_mesh()`, `vertex_count()`
- **Template parameters: `PascalCase_` (trailing underscore)** — `template <class Tag_, class Deleter_>`,
  `template <size_t QueueCount_>`
- Private members: trailing underscore — `impl_`, `entries_`. Public fields of plain structs: plain — `desc.name`
- Constants: `k_` prefix — `k_max_frames_in_flight`
- Macros: `BYTEE_RENDER_` prefix, `UPPER_SNAKE_CASE`
- Namespaces (all lowercase): `bytee::render`; ByteGPU as `bytee::gpu`, `bytee::gpu::graph`. Macros and code inside
  namespace `std` (e.g. `std::hash` specializations) spell names fully qualified: `::bytee::...`.
- Files: `snake_case.hpp` / `snake_case.cpp`, one main type per file. CMake modules: `snake_case.cmake`.
- Formatting enforced by `.clang-format`. Warnings are errors.

### Class / struct layout
In this order, omitting empty sections:
```cpp
class Example {
public:   // 1. public types: nested types and `using` aliases used outside the class
private:  // 2. member variables, plus private nested types used only internally
public:   // 3. public functions: constructors, destructor, operators, methods
private:  // 4. private functions, private constructors, friend declarations
};
```
Plain-data structs list their fields first, then any functions.

## Modern C++ (C++23)
- `std::string_view` for non-owning strings, `std::string` when owned. No `const char*` in APIs.
- `std::format` for formatting; `std::span` instead of pointer + count; `std::array` for fixed sizes.
- `enum class` always; bit flags with `core::Flags<Enum_>`.
- `[[nodiscard]]`, `constexpr`, `noexcept` where they apply. Designated initializers for descriptor structs.
- `std::source_location` instead of `__FILE__` / `__LINE__`.
- No owning raw pointers or naked `new`/`delete`.
- Templates when they are the right fit, **always constrained with concepts**. No template metaprogramming
  that hurts readability or compile times without a measured benefit.
