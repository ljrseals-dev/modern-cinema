# AGENTS.md – Offline LLM / Coding-Agent Hardening Guide

This repository is a modular C++20 3D game-engine workspace. It is deliberately structured so offline large language models and coding agents can continue engineering work without network access or prior conversation history.

The LLM is a development agent working against explicit repository contracts. It is not a required engine runtime or an external asset-authoring dependency.

## 1. Quick Orientation (read this first)

| File / Dir | Purpose |
|---|---|
| `llms.txt` | Machine-readable repository index and recommended reading order |
| `docs/ARCHITECTURE.md` | Engine objective, hardening rules, module boundaries, phase gates, locked conventions |
| `docs/HEURISTICS.md` | Offline engineering heuristics and known failure modes |
| `README.md` | Project summary, actual implementation status, build instructions |
| `docs/IMPLEMENTATION_STATUS.md` | Verification evidence and explicit implementation limits |
| `CMakeLists.txt` | Top-level build, options, and module list |
| `engine-core/` | Math, allocators, job system, fixed-step clock |
| `engine-ecs/` | Generational entities, sparse-set storage, transform hierarchy |
| `engine-rhi/` through `engine-editor/` | RHI, renderer, physics, assets, and editor foundation modules |
| `tests/` | Unit/module tests and pixel-level sprite scene test |
| `samples/scene_integration.cpp` | 120-frame headless ECS/physics/render-graph/Null-RHI integration scene with CSV diagnostics |

**Coordinate system (locked):** Right-handed, Y-up, depth range **[0, 1]**.  
**Runtime constraints:** No telemetry, no online SDKs, and no required internet after clone.

## 2. Hard Rules for Agents

1. **Never introduce stubs or `// TODO`.** Every function you touch must be complete and compilable.
2. **Respect phase gates.** Do not claim a phase complete until implementation, tests, and architecture documentation agree.
3. **Evidence before conclusions.** Inspect source and tests; distinguish code written from code built and run.
4. **Data-oriented first.** Prefer SoA, dense arrays, and arena allocation over pointer-chasing hierarchies on hot paths.
5. **Strict warnings.** Code must compile cleanly under `-Wall -Wextra -Wpedantic` (GCC/Clang) or `/W4` (MSVC).
6. **Zero new heavy dependencies** without explicit justification in `docs/ARCHITECTURE.md`; include license/provenance and offline-build review.
7. **Keep offline.** No runtime network calls, telemetry, analytics SDKs, or online services are required for core functionality.
8. **Preserve contracts.** Do not silently change coordinate, matrix, depth, allocator, entity-lifetime, or serialization contracts.
9. **No unsupported claims.** A module target or API declaration is not proof of a complete runtime feature.

## 3. How to Continue Development

### Preferred workflow for an offline LLM

```
1. Read llms.txt, this file, docs/ARCHITECTURE.md, and docs/HEURISTICS.md.
2. Read the public headers of the module you are about to touch.
3. Read the corresponding tests and inspect existing behavior.
4. Identify the exact phase goal and dependencies.
5. Implement the smallest complete change that satisfies the contract.
6. Add or extend tests that fail when the behavior is broken.
7. Build and run the affected tests; record anything not run.
8. Update README.md, docs/ARCHITECTURE.md, llms.txt, and implementation status when repository facts change.
```

### Current phase map

- **Phase 1** – Repository audit, architecture, and build skeleton → DONE.
- **Phase 2** – Core math, memory, ECS, and tests → IMPLEMENTED.
- **Phase 3** – RHI/rendering foundation → Null RHI and headless submission implemented; native windowing, GPU backend, and visible frame remain unimplemented.
- **Phase 4** – Render graph and physics foundation → Render graph, AABB/BVH broad-phase, and basic integration implemented; PBR, GPU culling, and full collision/dynamics remain unimplemented.
- **Phase 5** – Asset/editor foundation → Validated binary mesh serialization and editor state model implemented; interchange import, scene serialization, graphical editor, and hot reload remain unimplemented.
- **Phase 6** – Sprite and scene integration foundation → CPU RGBA/Indexed4 sprite compositing, deterministic lossy character-art bake, and headless 120-frame integration scene implemented; GPU sprite backend and native presentation remain unimplemented.
- **Phase 7** – Modern Cinema post pipeline (`engine-cinema`) -> CPU nine-stage reference, tests, and deterministic sample implemented; GPU shader ports (HLSL/GLSL/WGSL) and native presentation remain unimplemented.
- **Phase 8** – AI editing surface (`engine-mcp`) -> stdio MCP server with the `cinema_*` toolset implemented; HTTP transport, authentication, and toolsets for ECS/physics/assets remain unimplemented.

Use `docs/IMPLEMENTATION_STATUS.md` as the evidence record. This map is not permission to skip tests or promote incomplete work to complete.

## 4. Key Contracts

### Math (`engine-core/include/engine/core/math.hpp`)

- `Mat4` is column-major.
- `Mat4::perspective` produces depth in **[0, 1]**.
- Quaternion axis-angle and rotation operations follow right-handed rotation.

### Allocators (`engine-core/include/engine/core/allocator.hpp`)

- `LinearAllocator` – bump pointer, reset at frame end; returns `nullptr` on OOM.
- `PoolAllocator<T, N>` – fixed-size allocation with no heap allocation after construction.
- `RingAllocator` – continuous overwrite semantics for streaming buffers.

### ECS (`engine-ecs/include/engine/ecs/registry.hpp`)

- Entities are generational (`index` + `generation`).
- Component storage is sparse-set based.
- Do not retain a bare entity index across frames or destruction boundaries.

### Clock (`engine-core/include/engine/core/clock.hpp`)

- Fixed timestep with spiral-of-death clamp.
- `alpha()` is the render interpolation factor.

### Assets (`engine-assets/include/engine/assets/assets.hpp`)

- Mesh input must be validated before serialization or use.
- Binary format is versioned, little-endian, and checksummed.
- Reject malformed lengths, out-of-range indices, and non-finite vertex data.

## 5. Adding a New Module or Feature

1. Create `engine-<name>/CMakeLists.txt` and public headers under `include/engine/<name>/`.
2. Link only against the correct upstream modules; preserve the acyclic dependency graph.
3. Add unit tests under `tests/`.
4. Document public API contracts and failure behavior in headers and `docs/ARCHITECTURE.md`.
5. Keep the required build offline and avoid unapproved dependencies.
6. Never break existing tests or weaken checks merely to make CI green.

## 6. Common Offline-LLM Pitfalls to Avoid

- Do **not** assume Vulkan headers or windowing libraries are present; no native graphics backend or window system is implemented.
- Do **not** add `std::shared_ptr` or virtual hierarchies on hot paths without a documented reason.
- Do **not** change right-handed / [0, 1] depth conventions without updating every dependent math function, contract, test, and architecture note.
- Do **not** treat the Null RHI backend as GPU execution or visible rendering.
- Do **not** treat the mesh serializer as a glTF/OBJ importer or a complete asset pipeline.
- Prefer explicit `[[nodiscard]]` and `noexcept` where the contract is pure and exception behavior permits it.
- Do not claim a test ran unless the command or CI result proves it.

## 7. Verification Command

Run after each relevant change:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DENGINE_ENABLE_ASAN=ON -DENGINE_ENABLE_UBSAN=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Also run the Release preset and any targeted tests relevant to the changed module. The current sprite and scene integration test names are `engine_test_sprites` and `engine_scene_integration`. If a command cannot be run, record it as **NOT RUN** rather than implying success.
