#pragma once

// ============================================================================
// engine-cinema - "Modern Cinema" 2.5D lit-pixel pipeline (CPU reference)
//
// Stage order is a contract. Swapping adjacent stages produces a wrong image:
//   1 composite  multiplane parallax (texel-snapped, sky-row atmosphere)
//   2 depth      G-buffer depth visualisation
//   3 normal     G-buffer normal visualisation
//   4 lit        normal-mapped lighting in high-resolution world space
//   5 fog        raymarched Henyey-Greenstein volumetric fog
//   6 bloom      anamorphic bloom (horizontal streak) + optional lens dirt
//   7 dof        golden-angle depth of field locked to the character plane
//   8 system_g   8x8 block-mapped curved-surface warp with virtual light
//   9 final      film grain + highlight shoulder
//
// Conventions: colours are linear float RGB in [0, inf) until the final stage.
// depth01: 0 = infinitely far (sky), 1 = nearest. Screen pixel origin is
// top-left; lighting converts to the engine's Y-up convention internally.
// ============================================================================

#include "engine/core/math.hpp"
#include "engine/sprites/sprite.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engine::cinema {

using core::Vec2;
using core::Vec3;

// ---------------------------------------------------------------------------
// Dense 2D grid. Frame = RGB float image, Plane = scalar field.
// ---------------------------------------------------------------------------
template <typename T>
class Grid {
public:
    Grid() = default;
    Grid(std::uint32_t width, std::uint32_t height, T fill = T{})
        : w_(width), h_(height), data_(static_cast<std::size_t>(width) * height, fill) {}

    [[nodiscard]] std::uint32_t width() const noexcept { return w_; }
    [[nodiscard]] std::uint32_t height() const noexcept { return h_; }
    [[nodiscard]] bool empty() const noexcept { return data_.empty(); }
    [[nodiscard]] std::size_t size() const noexcept { return data_.size(); }
    [[nodiscard]] T* data() noexcept { return data_.data(); }
    [[nodiscard]] const T* data() const noexcept { return data_.data(); }

    [[nodiscard]] T& at(std::uint32_t x, std::uint32_t y) noexcept { return data_[index(x, y)]; }
    [[nodiscard]] const T& at(std::uint32_t x, std::uint32_t y) const noexcept {
        return data_[index(x, y)];
    }
    // Edge-clamped read. Returns T{} on an empty grid.
    [[nodiscard]] T clamped(int x, int y) const noexcept {
        if (data_.empty()) return T{};
        const int cx = std::clamp(x, 0, static_cast<int>(w_) - 1);
        const int cy = std::clamp(y, 0, static_cast<int>(h_) - 1);
        return data_[index(static_cast<std::uint32_t>(cx), static_cast<std::uint32_t>(cy))];
    }
    // Bilinear read; (x, y) are continuous pixel coordinates, texel centres at +0.5.
    [[nodiscard]] T bilinear(float x, float y) const noexcept {
        const float fx = x - 0.5F;
        const float fy = y - 0.5F;
        const float x0f = std::floor(fx);
        const float y0f = std::floor(fy);
        const float tx = fx - x0f;
        const float ty = fy - y0f;
        const int x0 = static_cast<int>(x0f);
        const int y0 = static_cast<int>(y0f);
        const T a = clamped(x0, y0);
        const T b = clamped(x0 + 1, y0);
        const T c = clamped(x0, y0 + 1);
        const T d = clamped(x0 + 1, y0 + 1);
        const T top = a + (b - a) * tx;
        const T bottom = c + (d - c) * tx;
        return top + (bottom - top) * ty;
    }

private:
    [[nodiscard]] std::size_t index(std::uint32_t x, std::uint32_t y) const noexcept {
        return static_cast<std::size_t>(y) * w_ + x;
    }
    std::uint32_t w_ = 0, h_ = 0;
    std::vector<T> data_;
};

using Frame = Grid<Vec3>;
using Plane = Grid<float>;

// ---------------------------------------------------------------------------
// Scene description
// ---------------------------------------------------------------------------
struct Layer {
    const sprites::SpriteTexture* texture = nullptr;
    const sprites::Palette* palette = nullptr;
    float scroll_factor = 1.0F;  // 1.0 = character plane, >1 foreground framing
    float depth01 = 1.0F;        // 0 far .. 1 near
    bool backplate = false;      // opaque sky; its rows feed the atmosphere LUT
};

struct Camera {
    Vec2 position_px{};
    float zoom = 1.0F;
    float height_m = 2.0F;           // camera height above street level (fog)
    float focal_length_mm = 85.0F;   // long-lens compression, 85-200 mm
    float sensor_height_mm = 24.0F;
    [[nodiscard]] float vertical_fov() const noexcept {
        return 2.0F * std::atan(0.5F * sensor_height_mm / focal_length_mm);
    }
};

// position.x/y: output pixels (origin top-left). position.z: metres from camera.
struct PointLight {
    Vec3 position{};
    Vec3 color{1.0F, 1.0F, 1.0F};
    float intensity = 1.0F;
    float radius = 12.0F;  // metres to half falloff
};

struct LitSprite {
    const sprites::SpriteTexture* albedo = nullptr;
    const sprites::Palette* albedo_palette = nullptr;
    const sprites::SpriteTexture* normal = nullptr;  // optional; RGB = n*0.5+0.5
    const sprites::Palette* normal_palette = nullptr;
    std::int32_t x = 0, y = 0;  // top-left in output pixels
    float depth01 = 0.85F;
};

struct Scene {
    std::vector<Layer> layers;  // ordered back to front
    std::vector<LitSprite> sprites;
    std::vector<PointLight> lights;
};

// ---------------------------------------------------------------------------
// Parameters (defaults are the production starting values)
// ---------------------------------------------------------------------------
struct ParallaxParams {
    int atmosphere_steps = 12;        // discrete atmospheric weight steps
    int color_levels = 24;            // RGB levels per channel after blending
    float atmosphere_strength = 0.85F;
    float alpha_cutoff = 0.5F;        // coverage threshold for depth/normal stamping
    float edge_strength = 2.0F;       // alpha-gradient to normal tilt
};

struct LightingParams {
    Vec3 ambient{0.55F, 0.58F, 0.68F};
    float wrap = 0.35F;               // soft wrap so pixel art does not crush
    float pixels_per_meter = 8.0F;
    float depth_range_m = 30.0F;      // distance represented by depth01 == 0
};

struct FogParams {
    float density = 1.0F;             // multiplier on 1 / attenuation_distance_m
    float anisotropy = 0.55F;         // HG g, 0.4-0.7 for visible shafts
    float multiple_scatter = 0.85F;   // scalar approximation, 0.5-1.2
    float attenuation_distance_m = 60.0F;  // ~63% extinction at this distance
    float base_height_m = 0.0F;
    float height_falloff_m = 6.0F;    // keeps fog pooled at street level
    float light_gain = 6.0F;
    Vec3 ambient{0.05F, 0.06F, 0.08F};
    std::uint32_t steps = 48;
};

struct BloomParams {
    float threshold = 0.65F;
    float intensity = 0.75F;
    float anamorphic_ratio = 0.85F;   // 0 = round glow, ->1 = long horizontal streak
    std::uint32_t radius = 24;        // horizontal radius in pixels
    float lens_dirt_intensity = 0.35F;
    const Frame* lens_dirt = nullptr; // optional, must match the frame size
};

struct DofParams {
    float focus_distance_m = 4.5F;    // character plane
    float focal_range_m = 3.0F;
    float max_blur_px = 6.0F;
    std::uint32_t taps = 12;
};

struct SystemGParams {
    float bend = 0.35F;
    float yaw = 0.18F;
    float pitch = 0.05F;
    float focal = 2.2F;
    Vec3 light_dir{0.45F, 0.65F, 0.62F};
    float shade_min = 0.55F;
    float shade_max = 1.10F;
    std::uint32_t block_size = 8;     // Sony block-mapping quad size
};

struct GrainParams {
    float intensity = 0.10F;
    std::uint32_t seed = 0xC1AEA5U;
};

struct CinemaParams {
    ParallaxParams parallax;
    LightingParams lighting;
    FogParams fog;
    BloomParams bloom;
    DofParams dof;
    SystemGParams system_g;
    GrainParams grain;
    std::uint32_t frame_index = 0;    // animates grain deterministically
    bool enable_fog = true, enable_bloom = true, enable_dof = true;
    bool enable_system_g = true, enable_grain = true;
    // The "Modern Cinema" look: every value from the reference parameter sheet.
    [[nodiscard]] static CinemaParams modern_cinema() { return CinemaParams{}; }
};

// ---------------------------------------------------------------------------
// Results
// ---------------------------------------------------------------------------
inline constexpr std::size_t kStageCount = 9;
inline constexpr std::array<std::string_view, kStageCount> kStageNames{
    "composite", "depth", "normal", "lit", "fog", "bloom", "dof", "system_g", "final"};

struct CinemaTelemetry {
    std::uint64_t layer_pixels_sampled = 0;
    std::uint64_t sprite_pixels_stamped = 0;
    std::uint64_t light_evaluations = 0;
    std::uint64_t fog_samples = 0;
    std::uint64_t bloom_taps = 0;
    std::uint64_t dof_taps = 0;
    std::uint64_t warp_blocks = 0;
    std::uint64_t grain_pixels = 0;
};

struct GBuffer {
    Frame albedo;  // linear colour
    Frame normal;  // unit vectors, Y-up, +Z toward the viewer
    Plane depth;   // depth01
};

struct CinemaResult {
    std::array<Frame, kStageCount> stages;
    Plane system_g_jacobian;  // one value per block; 1 = undistorted
    CinemaTelemetry telemetry;
    [[nodiscard]] const Frame& final_frame() const noexcept { return stages[kStageCount - 1]; }
};

// ---------------------------------------------------------------------------
// Pure helpers (individually testable)
// ---------------------------------------------------------------------------
[[nodiscard]] int snap_offset(float raw_px) noexcept;
[[nodiscard]] float quantize_steps(float v, int steps) noexcept;
[[nodiscard]] float quantize_levels(float v01, int levels) noexcept;
[[nodiscard]] float henyey_greenstein(float cos_theta, float g) noexcept;

class SkyLut {
public:
    [[nodiscard]] static SkyLut from_layer(const Layer& backplate);
    [[nodiscard]] bool valid() const noexcept { return !rows_.empty(); }
    [[nodiscard]] Vec3 sample(float screen_y01) const noexcept;
private:
    std::vector<Vec3> rows_;
};

[[nodiscard]] bool validate(const Scene& scene, std::string* error = nullptr);

// ---------------------------------------------------------------------------
// Stages
// ---------------------------------------------------------------------------
[[nodiscard]] GBuffer compose_parallax(const Scene& scene, const Camera& camera,
                                       const ParallaxParams& params, std::uint32_t width,
                                       std::uint32_t height, CinemaTelemetry& telemetry);
void stamp_sprites(GBuffer& gbuffer, const Scene& scene, const LightingParams& lighting,
                   CinemaTelemetry& telemetry);
[[nodiscard]] Frame light_gbuffer(const GBuffer& gbuffer, const std::vector<PointLight>& lights,
                                  const LightingParams& lighting, CinemaTelemetry& telemetry);
void apply_fog(Frame& image, const Plane& depth, const std::vector<PointLight>& lights,
               const Camera& camera, const LightingParams& lighting, const FogParams& fog,
               CinemaTelemetry& telemetry);
void apply_bloom(Frame& image, const BloomParams& params, CinemaTelemetry& telemetry);
void apply_dof(Frame& image, const Plane& depth, const LightingParams& lighting,
               const DofParams& params, CinemaTelemetry& telemetry);
[[nodiscard]] Frame apply_system_g(const Frame& source, const SystemGParams& params,
                                   Plane* jacobian, CinemaTelemetry& telemetry);
void apply_grain(Frame& image, const GrainParams& params, std::uint32_t frame_index,
                 CinemaTelemetry& telemetry);
void apply_shoulder(Frame& image) noexcept;

// Runs the full ordered pipeline. Returns false (and fills `error`) on invalid input.
[[nodiscard]] bool render(const Scene& scene, const Camera& camera, const CinemaParams& params,
                          std::uint32_t width, std::uint32_t height, CinemaResult& out,
                          std::string* error = nullptr);

// ---------------------------------------------------------------------------
// I/O and procedural content
// ---------------------------------------------------------------------------
[[nodiscard]] bool to_surface(const Frame& frame, sprites::SpriteSurface& surface);
[[nodiscard]] Frame from_surface(const sprites::SpriteSurface& surface);
[[nodiscard]] bool write_ppm(const Frame& frame, const std::string& path);
[[nodiscard]] std::uint64_t frame_hash(const Frame& frame) noexcept;  // FNV-1a over 8-bit RGB

struct PlateSpec {
    std::uint32_t width = 640, height = 360;
    std::uint32_t seed = 1;
    float height01 = 0.55F;      // ridge height (ignored for sky plates)
    float hue_base = 0.10F;
    float hue_drift = 0.10F;
    float saturation = 0.55F;
    float value_top = 0.65F;
    float value_bottom = 0.35F;
    float noise_frequency = 4.0F;
    std::uint32_t octaves = 4;
    bool sky = false;            // opaque gradient instead of a ridge silhouette
    bool moon = false;           // crescent moon (sky plates)
};

// Painterly plate: multi-octave ridge, brush-stroke streaks, warm-to-cool hue drift.
[[nodiscard]] std::vector<sprites::Color> generate_plate(const PlateSpec& spec);

} // namespace engine::cinema
