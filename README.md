# Modern Cinema Workspace
game-engine-docs 


A modular C++20 3D game-engine foundation with a headless, deterministic development path. The repository is deliberately documented so offline LLMs and coding agents can continue engineering work without network access or prior conversation history.

The current build includes ten compiled engine modules and a deterministic Null rendering backend. It is not yet a complete desktop or GPU-rendering engine.

| | |
|---|---|
| **Project version** | 0.1.0 |
| **Language** | C++20 |
| **Build system** | CMake 3.20+ (CMake Presets require 3.21+) |
| **Primary workflow** | GCC/Clang, CTest, optional AddressSanitizer and UndefinedBehaviorSanitizer |
| **Runtime posture** | Headless-capable; no telemetry subsystem or runtime LLM dependency |

## Current implementation status

| Module | Current implementation | Boundary |
|---|---|---|
| `engine-core` | Math, linear/pool/ring allocators, worker job system, fixed-step clock | Core foundation |
| `engine-ecs` | Generational entities, sparse-set component storage, transform hierarchy/propagation | ECS foundation |
| `engine-rhi` | Resource descriptions, host-visible buffers/textures, command recording, swapchain state, device API, deterministic Null backend | Null backend only; no native GPU backend |
| `engine-renderer` | Camera matrices, dependency-ordered render graph, frame recording and RHI submission | Headless submission; no visible rendering |
| `engine-physics` | AABB overlap/ray tests, median-split BVH broad-phase queries, basic force/velocity integration | No full collision solver |
| `engine-assets` | Validated mesh data and versioned, checksummed little-endian binary mesh serialization | No glTF/OBJ/other interchange importer |
| `engine-editor` | Panel state, generational entity selection, profiler sample aggregation | State/model layer; no graphical editor UI |
| `engine-sprites` | RGBA and Indexed4 textures, palette cycling, sprite atlases/animation, CPU compositing, lossy character-art baking | CPU reference compositor; no GPU sprite backend |
| `engine-cinema` | “Modern Cinema” nine-stage CPU pipeline: texel-snapped multiplane parallax with sky-row atmosphere, G-buffer from alpha edges, normal-mapped deferred lighting, raymarched HG volumetric fog, anamorphic bloom, golden-angle DOF, 8×8 block-mapped System-G warp, film grain; procedural plates | CPU reference only; no GPU shader backend, single-threaded |
| `engine-mcp` | Model Context Protocol server core (JSON-RPC over newline-delimited messages), schema-validated tools with Read/Write/Execute access control, and a `cinema_*` toolset that lets any MCP client (including local/offline models) build, save/load, and render Modern Cinema scenes with undo | stdio transport only; no HTTP, no authentication, no resources or prompts |

These modules are compiled targets, not merely roadmap labels. The repository also includes independent CTest executables, a 120-frame headless scene integration test with CSV diagnostics, and a headless smoke sample. The sprite test verifies pixel output and lossy Indexed4 character-art conversion.

## What is Modern Cinema?

**Modern Cinema** is the engine’s nine-stage, CPU reference look pipeline for 2.5D lit-pixel scenes. It is not a full real-time game renderer and not a video codec — it is a deliberate, ordered stack that turns procedural parallax plates, point lights, and camera settings into a single cinematic frame (with optional intermediate stage dumps for debugging).

The design target is the kind of image language used in contemporary sci‑fi and industrial films: anamorphic lenses, shallow depth of field, volumetric atmosphere, and film grain — applied to multiplane, pixel-snapped art rather than pure 3D meshes.

<p align="center">
  <img src="docs/images/cinema_closeup.jpg" alt="Modern Cinema — 85mm anamorphic close-up: face track, rain on helmet, shallow DOF" width="100%" />
  <br />
  <em>Close-up language — 85mm anamorphic, face track, rain, volumetric haze, film grain</em>
</p>

<p align="center">
  <img src="docs/images/cinema_dolly.jpg" alt="Modern Cinema — 35mm anamorphic dolly through rainy industrial walkway" width="100%" />
  <br />
  <em>Dolly language — 35mm anamorphic, wet street reflections, practical lights, atmosphere</em>
</p>

<p align="center">
  <img src="docs/images/cinema_crane.jpg" alt="Modern Cinema — 24mm anamorphic crane sweep over canyon and structure" width="100%" />
  <br />
  <em>Crane language — 24mm anamorphic, wide establishing, depth layers, long-lens compression feel</em>
</p>

### Pipeline order (non-negotiable)

Modern Cinema runs a fixed nine-stage stack. Stages are ordered so each transform assumes the previous one has already run:

| # | Stage | Role |
|---|---|---|
| 1 | Multiplane parallax | Texel-snapped layers, sky-row atmosphere, depth-scaled zoom |
| 2 | G-buffer from alpha edges | Normals and depth derived from plate silhouettes |
| 3 | Deferred lighting | Normal-mapped point lights, soft wrap, high-res shading |
| 4 | Volumetric fog | Raymarched Henyey–Greenstein scatter (God rays, haze) |
| 5 | Anamorphic bloom | Horizontal streak bloom + optional lens dirt |
| 6 | Depth of field | Golden-angle disc blur locked to a focus plane |
| 7 | System-G warp | Curved-surface projection and virtual-light shading |
| 8 | Film grain | Low-intensity grain that unifies pixel art and lighting |
| 9 | Final composite | Output frame (and optional per-stage PPM/PNG dumps) |

Swap adjacent stages and the look breaks: fog before lighting flattens surface bumps; bloom before anamorphic stretch yields a round glow instead of a streak; DOF before bloom prevents bokeh from sampling the glow.

### What the pictures demonstrate

The three frames above are **target language** for the pipeline — the kinds of shots the parameter sheet and camera tools are meant to approximate:

- **Close-up** — long lens, face track, shallow DOF, rain and helmet reflections, dense atmosphere.
- **Dolly** — mid lens, moving camera through a wet industrial corridor, practical lights, parallax and fog reinforcing depth.
- **Crane** — wide anamorphic establishing shot, layered depth (foreground ridges, mid structure, distant peaks), atmospheric perspective, long-lens compression feel even at 24mm.

In this repository those looks are driven by **procedural plates** (not film plates) and a **CPU reference** of the nine stages. GPU shader ports (HLSL / GLSL / WGSL) are the planned next step so the same math can run in real time; the CPU path remains the ground truth for validation.

### How agents drive it

`engine-mcp` exposes the same pipeline as MCP tools (`cinema_set_layer`, `cinema_set_light`, `cinema_set_camera`, `cinema_set_param`, `cinema_render`, plus save/load). An agent can build a scene, reject out-of-range values, undo, save a JSON “map,” and get back a PNG of any stage — including the kinds of cinematic framing suggested above. Details: [docs/MCP.md](docs/MCP.md) and [docs/CINEMA.md](docs/CINEMA.md).

## Build and test

### Recommended: CMake Presets

CMake 3.21 or newer is required for the checked-in presets. With Ninja installed:

```sh
cmake --preset debug
cmake --build --preset debug --parallel
ctest --preset debug
```

Supported presets:

| Preset | Purpose |
|---|---|
| `debug` | Debug build, tests and headless sample enabled |
| `debug-sanitized` | Debug build with AddressSanitizer and UndefinedBehaviorSanitizer |
| `release` | Optimized Release build, tests and headless sample enabled |

Run the same configure / build / test sequence with `debug-sanitized` or `release` as the preset name.

### Direct CMake configuration

For CMake 3.20 or newer, configure without presets:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Enable sanitizers through project options when using a compatible compiler:

```sh
cmake -S . -B build-sanitized -DCMAKE_BUILD_TYPE=Debug \
  -DENGINE_ENABLE_ASAN=ON -DENGINE_ENABLE_UBSAN=ON
cmake --build build-sanitized --parallel
ctest --test-dir build-sanitized --output-on-failure
```

Useful options:

- `ENGINE_BUILD_TESTS` (default: `ON`)
- `ENGINE_BUILD_SAMPLES` (default: `ON`)
- `ENGINE_ENABLE_ASAN` (default: `OFF`)
- `ENGINE_ENABLE_UBSAN` (default: `OFF`)
- `ENGINE_ENABLE_TSAN` (default: `OFF`)

See [Build Configuration](docs/BUILD_CONFIGURATION.md) for the preset workflow and [Implementation Status](docs/IMPLEMENTATION_STATUS.md) for verification evidence and limitations.

## MCP server (`engine-mcp`)

`engine_mcp_server` exposes Modern Cinema as a set of MCP tools over stdio. Any MCP client — cloud or offline — can create parallax layers and lights, move the camera, tune pipeline parameters, undo edits, save/load scenes as JSON, and render frames. A render returns a PNG (MCP image block), so a vision-capable model can inspect its own result and iterate.

```sh
engine_mcp_server --out ./renders --scenes ./scenes   # PPMs + persistent scenes
engine_mcp_server --read-only                         # inspect only
engine_mcp_server --no-execute                        # no renders
engine_mcp_server --tool-search                       # shrink tools/list for small-context models
```

Typical client configuration (shape varies by client):

```json
{
  "mcpServers": {
    "engine": {
      "command": "/path/to/engine_mcp_server",
      "args": ["--out", "renders", "--scenes", "scenes"]
    }
  }
}
```

### Safety model

- Every tool declares **Read**, **Write**, or **Execute**. `--read-only` / `--no-execute` refuse the corresponding tools.
- Arguments are validated against each tool’s JSON schema before any handler runs.
- Scene edits (including loads) are transactional: applied to a copy and committed only on success, with up to 64 undo steps.
- Bounded work: ≤16 layers, ≤8 lights, plates ≤2048×2048, render ≤1280×720.
- File writes: stage PPMs only with `--out DIR` (fixed names); scene JSON only with `--scenes DIR` and safe names (`[A-Za-z0-9_.-]{1,48}`).
- No authentication. stdio means only the launching process can talk to the server.

### Cinema tools

| Tool | Access | Purpose |
|---|---|---|
| `cinema_get_scene` | Read | Resolution, layers, lights, camera, undo depth |
| `cinema_list_params` | Read | Every tunable parameter with value and range |
| `cinema_list_scenes` | Read | Names of saved scenes |
| `cinema_set_layer` | Write | Create/update a parallax layer and its procedural plate |
| `cinema_remove_layer` | Write | Remove a layer |
| `cinema_set_light` | Write | Create/update a point light |
| `cinema_remove_light` | Write | Remove a light |
| `cinema_set_camera` | Write | Pan, zoom, height, lens |
| `cinema_set_resolution` | Write | Output size |
| `cinema_set_param` | Write | Set one pipeline parameter (range-checked) |
| `cinema_save_scene` | Write | Write scene JSON under `--scenes` |
| `cinema_load_scene` | Write | Load scene JSON (validated, undoable) |
| `cinema_undo` / `cinema_redo` / `cinema_reset` | Write | History |
| `cinema_render` | Execute | Returns a PNG of a chosen stage plus hashes and work counters |

Full protocol details, offline-model notes, scene format, and limits are in [docs/MCP.md](docs/MCP.md).

**Current limits of the MCP surface:** only the Modern Cinema scene is exposed. There are no tools for ECS, physics, assets, or gameplay logic. Verified with a scripted JSON-RPC client and unit tests; not yet against production MCP clients or live language models.

## CI

The GitHub Actions engine workflow exercises Debug, Debug + ASan/UBSan, and Release configurations. Each configuration configures, builds, and runs CTest. A separate README validation workflow checks the documentation and offline-agent contract.

The main-branch verification recorded in [Implementation Status](docs/IMPLEMENTATION_STATUS.md) passed all three engine configurations and README validation. CI results are tied to the recorded commit and should not be interpreted as proof of features outside the implemented scope.

## Offline LLM and coding-agent hardening

The LLM is a development agent operating against an explicit repository contract; it is not a required runtime subsystem of the engine. The project keeps the information needed for safe continuation in version-controlled files rather than relying on hidden conversation context or network services.

- [`llms.txt`](llms.txt) — machine-readable entry index and reading order
- [`AGENTS.md`](AGENTS.md) — agent hard rules, module workflow, and verification requirements
- [`docs/HEURISTICS.md`](docs/HEURISTICS.md) — offline engineering heuristics and failure modes
- [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) — source of truth for module boundaries, phase gates, and locked conventions
- Public headers and tests define the implementation contracts

The hardening contract requires complete compilable changes, no stubs or TODO placeholders, data-oriented design on hot paths, strict compiler warnings, no unapproved heavy dependencies, offline operation, and tests at each phase gate. Agents must inspect the relevant headers and tests before changing a module, preserve the right-handed Y-up and [0, 1] depth conventions, and update documentation when implementation status changes.

This describes the existing development workflow. It does not claim that a hosted or local LLM runtime, model connector, or automatic code-writing service is shipped in the engine.

## Current limitations and next engineering gates

This repository is a **headless engine foundation**, not a completed desktop-rendering game engine. In particular:

- Only `Backend::Null` is available. Vulkan, Direct3D 12, Metal, and WebGPU backends are not implemented.
- There is no OS window creation, native presentation surface, GPU execution, visible triangle, shader pipeline, PBR lighting, cascaded shadows, or GPU culling.
- The renderer records/submits through the Null RHI path; it does not display graphics.
- The asset module serializes the engine’s own binary mesh representation; interchange importers/exporters are not implemented.
- The editor is a state/model layer, not a dockable graphical application. Scene serialization and live code hot-reload are not implemented.
- Physics provides broad-phase spatial queries and basic integration, not a full collision solver or production rigid-body simulation.
- Modern Cinema runs on the CPU (~1 s/frame). GPU shader ports (HLSL / GLSL / WGSL) are the planned next step for that pipeline; the CPU code remains the reference.
- `engine-mcp` has no HTTP transport, no authentication, and no resources/prompts. Scene save/load is implemented for Modern Cinema only.

The next substantial engineering gates are a real platform/windowing layer, at least one native graphics backend with an end-to-end rendered frame, asset interchange import with hostile-input coverage, deeper physics/editor implementations, and additional MCP toolsets (ECS, physics, assets). Each gate must retain the offline-agent hardening rules and be marked complete only after implementation and repeatable tests demonstrate it.

## Project documentation

- [Architecture and implementation contract](docs/ARCHITECTURE.md)
- [Build configuration](docs/BUILD_CONFIGURATION.md)
- [Implementation and verification status](docs/IMPLEMENTATION_STATUS.md)
- [MCP server](docs/MCP.md)
- [Sprite system contracts and bake pipeline](docs/SPRITE_SYSTEM.md)
- [Headless scene integration test](docs/SCENE_INTEGRATION_TEST.md)
- [Offline agent heuristics](docs/HEURISTICS.md)

## License

This project is licensed under the [MIT License](LICENSE).
