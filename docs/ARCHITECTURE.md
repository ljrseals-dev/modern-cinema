# Engine Workspace – Architecture and Implementation Contract

**Date:** 2026-12-03  
**Status:** Modular C++20 engine foundation; implementation status is tracked in [IMPLEMENTATION_STATUS.md](IMPLEMENTATION_STATUS.md)  
**Primary language:** C++20 (CMake)  
**Design constraints:** data-oriented, offline-first, no runtime telemetry subsystem (test-scene diagnostics only), deterministic headless development path

## 1. Project Objective and Offline-Agent Hardening

This repository is a modular C++20 3D game-engine workspace deliberately structured so offline LLMs and coding agents can continue engineering work without network access or prior conversation history.

The LLM is an engineering agent operating against repository contracts. It is not a required engine runtime, external geometry service, or substitute for engine subsystems. The hardening model is stored in version-controlled documentation:

- `llms.txt` provides the machine-readable entry point and reading order.
- `AGENTS.md` defines non-negotiable coding, dependency, offline, and verification rules.
- `docs/HEURISTICS.md` records implementation heuristics and known failure modes.
- Public headers define API contracts; tests prove required behavior.
- This document defines architecture, module dependencies, phase gates, and locked conventions.

### Agent hardening rules

1. Read the index, agent rules, architecture, relevant public headers, and corresponding tests before editing.
2. Never introduce stubs, placeholder implementations, or `// TODO`; every touched function must be complete and compilable.
3. Preserve phase gates: implement, test, and document a phase before advancing.
4. Prefer dense data, SoA, and arena allocation on hot paths; avoid pointer-heavy structures and hidden per-entity allocations.
5. Compile cleanly under strict warnings and use sanitizers where supported.
6. Do not add heavy dependencies without explicit architectural justification.
7. Keep required engine functionality offline; no runtime network calls, telemetry, or online SDK dependency.
8. Preserve the locked right-handed Y-up coordinate system and [0, 1] projection depth range unless a deliberate, fully tested architecture change is approved.

The agent workflow is a development and verification contract. No LLM runtime or model connector is implied by these rules.

## 2. Current Module Boundaries

| Module | Current responsibility | Implemented boundary |
|---|---|---|
| `engine-core` | Math, allocators, worker job system, fixed-step clock | Core foundation |
| `engine-ecs` | Generational entities, sparse-set storage, transform hierarchy | ECS foundation |
| `engine-rhi` | Resource descriptions, host-visible resources, command recording, device/swapchain API | Deterministic Null backend; no native GPU backend |
| `engine-renderer` | Camera matrices, dependency-ordered render graph, frame recording and RHI submission | Headless submission; no visible rendering |
| `engine-physics` | AABB queries, BVH broad-phase, basic integration | No full collision solver |
| `engine-assets` | Mesh validation and versioned/checksummed binary mesh serialization | No interchange importer/exporter |
| `engine-editor` | Panel state, entity selection, profiler sample aggregation | State/model layer; no graphical editor UI |
| `engine-sprites` | RGBA/Indexed4 textures, palette cycling, atlas/animation metadata, CPU compositing and lossy Indexed4 character-art baking | CPU reference compositor; no GPU sprite backend |
| `engine-cinema` | Nine-stage Modern Cinema pipeline (parallax, G-buffer, lighting, fog, bloom, DOF, System-G warp, grain), procedural plates, PPM export | CPU reference; stage order is a locked contract; depends on `engine-core` and `engine-sprites` only |
| `engine-mcp` | MCP server core, JSON and PNG encoders, `cinema_*` toolset with undoable edits | Transport-agnostic core; depends on `engine-core`, `engine-sprites`, `engine-cinema`; tools declare Read/Write/Execute access |

These are compiled CMake targets. See [IMPLEMENTATION_STATUS.md](IMPLEMENTATION_STATUS.md) for the recorded verification evidence and the exact unsupported features. Do not infer GPU, windowing, full physics, asset interchange, or graphical editor capabilities from the existence of a module target.

The headless scene integration test exercises ECS transforms, physics, spatial queries, render-graph execution, editor profiling, and Null RHI submission. Its per-frame counters and CPU timings are test diagnostics, not a runtime telemetry subsystem. The sprite test exercises actual CPU-composited pixels and deterministic lossy conversion from RGBA source art to Indexed4 runtime textures. See `docs/SCENE_INTEGRATION_TEST.md` and `docs/SPRITE_SYSTEM.md`.

## 3. Dependency Graph

```
engine-core
    |
    +-- engine-ecs
    |      |
    |      +-- engine-renderer <-- engine-rhi
    |      +-- engine-physics
    |      +-- engine-editor
    |
    +-- engine-assets
    |
    +-- samples / tests
```

Dependencies must remain explicit and acyclic. Keep platform-specific and graphics-API dependencies behind the relevant module boundary. Do not add a network-fetched dependency to the required build.

## 4. Build and Quality Contract

- CMake 3.20+ for direct configuration; CMake 3.21+ for the checked-in presets.
- C++20, extensions disabled.
- Strict warnings: `-Wall -Wextra -Wpedantic` for GCC/Clang and `/W4` for MSVC.
- Optional ASan, UBSan, and TSAN configurations.
- CTest-based verification; tests are separate executables where test translation units define their own `main()`.
- No required external telemetry SDK, online service, or runtime network access.
- New dependencies require a documented reason, license/provenance review, and reproducible offline build behavior.

## 5. Phase Gates and Current State

| Phase | Scope | Current state |
|---|---|---|
| 1 | Repository audit, design constraints, and build skeleton | Complete |
| 2 | Core math, memory, ECS, and tests | Implemented and verified |
| 3 | RHI and rendering foundation | Null RHI, command recording, headless renderer submission implemented; native windowing, GPU backend, and visible frame remain unimplemented |
| 4 | Render graph and physics foundation | Render graph, AABB/BVH broad-phase, and basic integration implemented; PBR, GPU culling, and full collision/dynamics remain unimplemented |
| 5 | Asset and editor foundation | Validated binary mesh serialization and editor state model implemented; interchange import, scene serialization, graphical editor, and hot reload remain unimplemented |
| 6 | Sprite foundation and headless scene integration | CPU sprite compositing, Indexed4 character-art bake, and a 120-frame headless integration scene implemented and CI-tested; GPU sprite submission and native presentation remain unimplemented |

Every phase ends with a verification gate. A phase is complete only when its implementation, tests, and documentation agree. The module boundaries above describe the present tree; the unimplemented capabilities in the rightmost column remain future work.

## 6. Coordinate and Depth Conventions (Locked)

- Right-handed coordinate system.
- Y is up.
- View-space Z convention is documented by the math API; do not silently invert handedness.
- Projection depth range is **[0, 1]**.
- Matrices are column-major.
- Any change to these conventions must update dependent math functions, public contracts, tests, and this document together.

## 7. Asset and Input Safety

Engine asset data is untrusted input. Validate file signatures, versions, payload lengths, integer arithmetic, checksums, indices, and floating-point finiteness before accepting data. Parsing must fail closed and must not partially replace a caller's existing valid asset on failure. Add malformed-input and boundary tests for each new format.

## 8. Change Acceptance

A feature is not complete because a header or target exists. Acceptance requires:

1. A complete implementation within the documented module boundary.
2. Public API contracts and error behavior documented.
3. Tests that fail when the behavior is broken, including relevant malformed-input and boundary cases.
4. Successful configure, build, and CTest runs in the affected configurations.
5. Updated implementation status and agent index where the change alters repository facts.
6. No claim of runtime, platform, graphics, or LLM capability without a working implementation and repeatable evidence.
