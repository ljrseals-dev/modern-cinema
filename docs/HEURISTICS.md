# Heuristics for Offline Large Language Models

This document exists so that an offline LLM can make high-quality decisions without external search or conversation history.

## Decision Heuristics

### When choosing data layout
- Prefer **dense arrays / SoA** for anything iterated every frame (transforms, renderables, velocities).
- Use **sparse-set** (already implemented) for components that are optional or sparse.
- Never put `std::vector` or heap allocations inside a per-entity hot-path struct.

### When writing math
- Always document whether a matrix is column-major or row-major (this codebase = column-major).
- Prefer `noexcept` and `[[nodiscard]]` on pure functions.
- Depth range is locked to **[0, 1]**; never emit a classic OpenGL-style [-1, 1] projection without an explicit conversion helper and a note in ARCHITECTURE.md.

### When adding memory management
- Frame-transient data → `LinearAllocator` (reset every frame).
- Fixed-size frequent objects → `PoolAllocator`.
- Streaming / ring buffers → `RingAllocator`.
- Only fall back to `new` / `std::vector` for cold-path or editor-only data.

### When touching the ECS
- Entity IDs are generational; never store a raw index across frames without the generation.
- Hierarchy propagation is currently recursive; if you need deeper trees or better cache behaviour, replace it with an explicit topological sort into a flat array, then batch-multiply.

### When implementing a new phase
1. Read the phase description in `docs/ARCHITECTURE.md`.
2. Look at the public headers of the modules you will depend on.
3. Write the minimal complete implementation that satisfies the phase goal.
4. Add tests that would fail if the feature were broken.
5. Update the phase status tables in both README.md and ARCHITECTURE.md.

### Style heuristics
- Headers are the source of truth; keep them readable.
- Prefer free functions in the appropriate namespace over deep class hierarchies.
- Comments should state **intent and contracts**, not restate the code.
- No emoji in source or docs that will be parsed by tools.

## Failure Modes to Avoid

| Symptom | Likely cause | Fix |
|---------|--------------|-----|
| Tests fail after math change | Handedness or depth range drift | Re-read math.hpp contracts and ARCHITECTURE.md |
| ASan reports on allocator | Misaligned allocate or use-after-reset | Check alignment argument and lifetime |
| Entity appears invalid | Stale handle after destroy | Always re-fetch or store full generational ID |
| Build pulls network | Accidental FetchContent of non-vendored dep | Remove or vendor; document in ARCHITECTURE.md |

## Token-Efficient Reading Order for an LLM

1. `llms.txt` (this index)
2. `AGENTS.md` (rules)
3. `docs/ARCHITECTURE.md` (design + phases)
4. The specific header(s) you are about to edit
5. The corresponding test file
