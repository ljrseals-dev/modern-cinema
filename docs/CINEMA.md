# Modern Cinema (`engine-cinema`)

A deterministic CPU reference for the 2.5D lit-pixel look: hand-placed pixel
layers living in a lit, foggy, cinematically post-processed space. Every
parameter below is a named field with the production starting value as its default
(`CinemaParams::modern_cinema()`).

Depends on `engine-core` and `engine-sprites` only. No GPU API, no assets, no network.

## Stage order (locked contract)

| # | Stage | Function | Why here |
|---|---|---|---|
| 1 | composite | `compose_parallax` | Depth scaffolding must exist before lighting |
| 2 | depth | (G-buffer) | Fog, DOF and lighting read it |
| 3 | normal | (G-buffer) | Alpha-edge and sprite normal maps |
| 4 | lit | `light_gbuffer` | Before fog, or fog flattens surface bumps |
| 5 | fog | `apply_fog` | Needs lit surfaces to occlude |
| 6 | bloom | `apply_bloom` | Before DOF so bokeh samples the glow |
| 7 | dof | `apply_dof` | Blurs art and lighting together |
| 8 | system_g | `apply_system_g` | After all 2.5D content is composited |
| 9 | final | `apply_grain`, `apply_shoulder` | Last; unifies pixel art and lighting |

`render()` runs all nine and returns every intermediate frame, so each stage can be
inspected, hashed, or diffed in isolation.

## Contracts

- **Colour** is linear float RGB, unbounded until the final highlight shoulder.
- **depth01**: 0 = infinitely far (sky, unlit/emissive), 1 = nearest. Metres from
  camera = `(1 - depth01) * LightingParams::depth_range_m`.
- **Screen pixels** have a top-left origin. Lighting converts to the engine's Y-up
  convention internally; normals are Y-up with +Z toward the viewer.
- **PointLight** `position.x/y` are output pixels, `position.z` is metres from camera.
- **Determinism**: single-threaded, no clocks, no unseeded randomness. Same inputs
  give the same `frame_hash` on every run. Grain animates via `CinemaParams::frame_index`.

## Parameters

| Area | Field | Default | Note |
|---|---|---|---|
| Parallax | scroll factors | 0.03 / 0.14 / 0.38 / 1.00 / 1.38 | Per `Layer`; 1.0 is the character plane |
| Parallax | texel snap | `floor(offset + 0.5)` | `snap_offset`; kills pixel crawl |
| Parallax | atmosphere | 12 steps, 24 levels | Sky LUT sampled by SCREEN row, not layer-local row |
| Parallax | zoom coupling | `1 + (zoom - 1) * scroll` | Distant layers barely scale |
| Lighting | ambient / wrap | (0.55, 0.58, 0.68) / 0.35 | Computed at output resolution, not sprite resolution |
| Fog | anisotropy | 0.55 | HG g, 0.4-0.7 gives visible shafts |
| Fog | multiple scatter | 0.85 | Scalar approximation, 0.5-1.2 |
| Fog | attenuation distance | 60 m | About 63% extinction at this distance |
| Fog | steps | 48 | Banding below, wasted time above |
| Bloom | threshold / intensity | 0.65 / 0.75 | |
| Bloom | anamorphic ratio | 0.85 | Vertical radius = radius * (1 - ratio), so the glow streaks horizontally |
| Bloom | lens dirt | 0.35 | Optional `Frame` the size of the image |
| DOF | focus / range / blur | 4.5 m / 3 m / 6 px | Focus is the character plane; 12 golden-angle taps |
| System-G | bend, yaw, pitch, focal | 0.35, 0.18, 0.05, 2.2 | |
| System-G | block size | 8 | Corners are warped exactly; pixels inside a block interpolate |
| Grain | intensity | 0.10 | |
| Camera | lens | 85 mm on a 24 mm sensor | `vertical_fov()`; long-lens compression |

## System-G Jacobian

`apply_system_g` can return one value per block: the ratio of the block's warped
source-space area to its output-space area. 1 means undistorted. Blocks far from 1 are
where the local interpolation is least accurate, which is the reason block mapping uses
small quads.

## Usage

```cpp
#include "engine/cinema/cinema.hpp"
using namespace engine::cinema;

Scene scene;                       // layers back to front, sprites, lights
Camera camera;                     // position_px, zoom, lens
CinemaResult result;
std::string error;
if (render(scene, camera, CinemaParams::modern_cinema(), 640, 360, result, &error)) {
    sprites::SpriteSurface surface;
    to_surface(result.final_frame(), surface);   // 8-bit RGBA via engine-sprites
}
```

`samples/cinema_scene.cpp` builds a procedural scene (painterly plates, a normal-mapped
lamp post, one lantern light) and writes `cinema_01_composite.ppm` through
`cinema_09_final.ppm`. Telemetry counters (`CinemaTelemetry`) are deterministic work
counts, not timings.

## Verification

`tests/test_cinema.cpp` covers: texel snapping, quantisation, HG normalisation and
forward bias, sky LUT, per-layer scroll and zoom coupling, alpha-edge normals,
lighting, fog (near untouched, far hazed, lamp adds forward scatter), bloom energy
and anamorphic aspect, DOF focus behaviour, System-G identity and Jacobian,
grain determinism, surface round trip, plate generation, stage determinism with all
nine stages, stage toggles, and input rejection.

## Known limits

- CPU only and single-threaded; the 640x360 sample takes about one second per render in
  Release. There are no HLSL/GLSL/WGSL ports in this repository yet.
- Multiple scattering is a scalar multiplier, not an integral; bright, high-albedo fog
  is slightly underestimated.
- DOF is a gather blur with no foreground/background occlusion handling, so sharp
  foreground edges can bleed into blurred background.
- Lighting is unshadowed Lambert with wrap; no shadow maps.
- Layer depth is flat per layer; sprites carry one depth each.
- The System-G warp is bilinear within each block; blocks are not independently
  affine-inverted from forward-mapped corners as in the original patents.
- Output is not bit-identical across compilers with different libm; compare with
  tolerances, not exact hashes, across platforms.
