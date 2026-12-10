# MCP server (`engine-mcp`)

Lets an AI agent edit and render a Modern Cinema scene through the Model Context
Protocol. The server is model-agnostic: it speaks MCP, so any MCP client works, whether
the model behind it is a cloud service or runs offline on your machine.

Implemented transport: **stdio** (one JSON-RPC message per line on stdin, one response
per line on stdout, diagnostics on stderr). The server core (`engine::mcp::Server`) is
transport-agnostic; there is no HTTP transport yet.

## Run

```sh
engine_mcp_server --out ./renders --scenes ./scenes   # PPMs + persistent scenes
engine_mcp_server --read-only                         # inspect only: write tools are denied
engine_mcp_server --no-execute                        # no renders
engine_mcp_server --tool-search                       # tools/list returns 3 meta-tools (small-context models)
```

Typical client configuration (shape varies by client; check your client's docs):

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

## Protocol support

| Method | Support |
|---|---|
| `initialize` | Yes. Negotiates 2025-06-18, 2025-03-26 or 2024-11-05; unknown versions get 2025-06-18 |
| `ping`, `tools/list`, `tools/call` | Yes |
| notifications (e.g. `notifications/initialized`) | Accepted, no response |
| Resources, prompts, sampling, progress, cancellation | Not implemented |
| JSON-RPC batches | Rejected (invalid request) |

Limits: messages over 4 MiB are refused; JSON nesting over 32 levels is refused.

## Safety model

- Every tool declares **Read**, **Write**, or **Execute**. `readOnlyHint` is sent to
  clients, and the server itself refuses Write/Execute tools when started with
  `--read-only` / `--no-execute`. The policy also applies to calls made through the
  tool-search `call_tool`.
- Arguments are validated against each tool's JSON schema before any handler runs
  (type, required, enum, minimum, maximum, array length, string length, unknown
  fields). Weak models get a precise error message instead of corrupting state.
- Scene edits are transactional: an edit is applied to a copy and committed only if it
  succeeds, with up to 64 undo steps (`cinema_undo`, `cinema_redo`, `cinema_reset`).
  Loads go through the same path, so a bad file never corrupts the in-memory scene.
- Bounded work: at most 16 layers, 8 lights, plates up to 2048x2048, render up to
  1280x720.
- File writes:
  - Stage PPMs only when `--out DIR` is given, and only to fixed names
    (`cinema_NN_<stage>.ppm`); a client cannot choose a path.
  - Scene JSON only when `--scenes DIR` is given, and only under that directory as
    `<safe-name>.json`. Names are restricted to `[A-Za-z0-9_.-]{1,48}`; path
    components and leading dots are rejected.
- There is **no authentication**. stdio means only the process that launched the
  server can talk to it. Do not put this behind a network socket without adding it.

## Tools (toolset `cinema`)

| Tool | Access | Purpose |
|---|---|---|
| `cinema_get_scene` | Read | Resolution, layers, lights, camera, undo depth |
| `cinema_list_params` | Read | Every tunable parameter with value and range |
| `cinema_list_scenes` | Read | Names of saved scenes in the scenes directory |
| `cinema_set_layer` | Write | Create/update a parallax layer and its procedural plate |
| `cinema_remove_layer` | Write | Remove a layer |
| `cinema_set_light` | Write | Create/update a point light |
| `cinema_remove_light` | Write | Remove a light |
| `cinema_set_camera` | Write | Pan, zoom, height, lens |
| `cinema_set_resolution` | Write | Output size |
| `cinema_set_param` | Write | Set one pipeline parameter (range-checked) |
| `cinema_save_scene` | Write | Write the current scene as JSON (`--scenes` required) |
| `cinema_load_scene` | Write | Replace the in-memory scene from JSON (validated, undoable) |
| `cinema_undo` / `cinema_redo` / `cinema_reset` | Write | History |
| `cinema_render` | Execute | Returns a PNG of a chosen stage plus per-stage hashes and work counters |

`cinema_render` returns an MCP `image` block, so a vision-capable model can look at its
own result and iterate. The PNG is uncompressed (no zlib dependency); the default width
is 256 px to keep responses small, up to 640.

### Scene file format

Scenes are small JSON documents (not tile maps or gameplay levels). Layout:

```json
{
  "format": "engine-cinema-scene",
  "version": 1,
  "width": 640,
  "height": 360,
  "layers": [ { "name": "...", "scroll_factor": 1.0, "depth01": 1.0, "backplate": false, "plate": { ... } } ],
  "lights": [ { "name": "...", "x": 0, "y": 0, "z_m": 3, "color": [1,1,1], "intensity": 1, "radius": 1 } ],
  "camera": { "x": 0, "y": 0, "zoom": 1, "height_m": ..., "focal_length_mm": ..., "sensor_height_mm": ... },
  "params": { "fog.anisotropy": 0.55, "enable_grain": true, ... }
}
```

Load validates format, version, sizes, counts, and every parameter range. Unknown
parameter keys are ignored so older clients can still load newer files that add fields.

## Using offline / local models

The server does not care which model drives it. Two ways to connect one:

1. **An MCP-capable local client or agent shell** that can run a local model and launch
   stdio servers: configure `engine_mcp_server` as above.
2. **Your own thin loop**: send the output of `tools/list` to a local model server that
   supports tool calling, execute each requested call with `tools/call`, and feed the
   result back.

Practical notes, none of which have been tested against specific models here:

- Small local models are less reliable at tool calling than large hosted ones. Use
  `--tool-search` to shrink the tool list, keep the system prompt short, and rely on the
  server's schema errors: they name the failing field, which is usually enough for a
  model to retry correctly.
- Image results are only useful if the model is vision-capable. Text-only models can use
  `stage_hashes`, `telemetry`, and parameter reads, but cannot judge how a frame looks.
- Parameters are range-checked, so a confused model cannot push the pipeline into
  invalid states, but it can still produce an ugly scene. Undo is cheap.

## Limits and what is not built

- Only the Modern Cinema scene is exposed. There are no tools for the ECS, physics,
  assets, or gameplay logic, so this edits a look, not a game.
- No HTTP/SSE transport, no authentication, no resources or prompts.
- Layers are procedural plates; importing artwork is not exposed yet.
- Verified with a scripted JSON-RPC client and unit tests only; not with a production MCP
  client or any language model.
