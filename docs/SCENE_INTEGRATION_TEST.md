# Headless Scene Integration Test

The `engine_scene_integration` executable is a deterministic, 120-frame integration scene. It connects the existing engine modules rather than testing each module in isolation:

- ECS entities and local/world transform propagation, including a parent-child relationship.
- Physics force integration updates the root entity's local transform before world-transform propagation.
- A rebuilt broad-phase spatial index queries around the moving body; the visible-item count drives the renderer's draw instance count through a dependency-ordered render graph.
- Renderer frame recording and submission through the Null RHI backend.
- Editor entity selection and aggregated profiler samples.

The executable emits one CSV telemetry row per frame to standard output, including fixed timestep, root/child world positions, body position and velocity, broad-phase hits, draw instance count, render-graph pass executions, submitted-frame count, and measured simulation/render CPU time. It ends with `SCENE_TEST_PASS` only after its subsystem counters and invariants pass.

## Run

```sh
cmake --preset debug
cmake --build --preset debug --parallel 2
ctest --test-dir build/debug -R engine_scene_integration --verbose
```

Repeat with `debug-sanitized` and `release` for sanitizer and optimized builds.

## Scope

This is an automated headless integration scene. It verifies scene data flow, deterministic simulation steps, render-graph callbacks, and command submission. The Null RHI does not display pixels or exercise a GPU, native window, swapchain presentation, shader pipeline, or visual output. CPU timings are diagnostic telemetry, not performance benchmarks or GPU timings.
