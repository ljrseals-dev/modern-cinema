#include "engine/cinema/cinema.hpp"

#include <cmath>
#include <cstdio>

namespace engine::cinema {

namespace {

constexpr float kGoldenAngle = 2.39996323F;
constexpr std::uint32_t kMaxDimension = 8192;

[[nodiscard]] float luminance(const Vec3& c) noexcept {
    return 0.2126F * c.x + 0.7152F * c.y + 0.0722F * c.z;
}

[[nodiscard]] Vec3 color_to_vec(const sprites::Color& c) noexcept {
    return {static_cast<float>(c.r) / 255.0F, static_cast<float>(c.g) / 255.0F,
            static_cast<float>(c.b) / 255.0F};
}

[[nodiscard]] std::uint8_t to_byte(float v) noexcept {
    const float c = std::clamp(v, 0.0F, 1.0F);
    return static_cast<std::uint8_t>(std::lround(c * 255.0F));
}

[[nodiscard]] Vec3 hadamard(const Vec3& a, const Vec3& b) noexcept {
    return {a.x * b.x, a.y * b.y, a.z * b.z};
}

// Converts metres-from-camera into a toward-the-viewer height in pixels.
[[nodiscard]] float view_z_px(float dist_m, const LightingParams& l) noexcept {
    return (l.depth_range_m - dist_m) * l.pixels_per_meter;
}

[[nodiscard]] float hash01(std::uint32_t x, std::uint32_t y, std::uint32_t seed) noexcept {
    std::uint32_t h = x * 374761393U ^ y * 668265263U ^ seed * 2246822519U;
    h = (h ^ (h >> 13U)) * 1274126177U;
    h ^= h >> 16U;
    return static_cast<float>(h & 0xFFFFFFU) / 16777216.0F;
}

[[nodiscard]] float smooth(float t) noexcept { return t * t * (3.0F - 2.0F * t); }

[[nodiscard]] float value_noise_2d(std::uint32_t seed, float x, float y) noexcept {
    const float xf = std::floor(x);
    const float yf = std::floor(y);
    const std::int32_t xi = static_cast<std::int32_t>(xf);
    const std::int32_t yi = static_cast<std::int32_t>(yf);
    const float fx = smooth(x - xf);
    const float fy = smooth(y - yf);
    const auto r = [&](std::int32_t ox, std::int32_t oy) {
        return hash01(static_cast<std::uint32_t>(xi + ox), static_cast<std::uint32_t>(yi + oy),
                      seed);
    };
    const float a = r(0, 0) + (r(1, 0) - r(0, 0)) * fx;
    const float b = r(0, 1) + (r(1, 1) - r(0, 1)) * fx;
    return a + (b - a) * fy;
}

[[nodiscard]] Vec3 hsv_to_rgb(float h, float s, float v) noexcept {
    const float hh = (h - std::floor(h)) * 6.0F;
    const float c = v * s;
    const float x = c * (1.0F - std::abs(std::fmod(hh, 2.0F) - 1.0F));
    float r = 0.0F, g = 0.0F, b = 0.0F;
    switch (static_cast<int>(hh)) {
        case 0: r = c; g = x; break;
        case 1: r = x; g = c; break;
        case 2: g = c; b = x; break;
        case 3: g = x; b = c; break;
        case 4: r = x; b = c; break;
        default: r = c; b = x; break;
    }
    const float m = v - c;
    return {r + m, g + m, b + m};
}

[[nodiscard]] std::vector<float> gaussian_kernel(std::uint32_t radius) {
    std::vector<float> k(static_cast<std::size_t>(radius) * 2U + 1U);
    const float sigma = std::max(0.5F, static_cast<float>(radius) * 0.5F);
    float sum = 0.0F;
    for (std::size_t i = 0; i < k.size(); ++i) {
        const float d = static_cast<float>(i) - static_cast<float>(radius);
        k[i] = std::exp(-(d * d) / (2.0F * sigma * sigma));
        sum += k[i];
    }
    for (float& w : k) w /= sum;
    return k;
}

struct WarpSample {
    float u = 0.0F, v = 0.0F, shade = 1.0F;
};

[[nodiscard]] WarpSample warp_point(float x01, float y01, const SystemGParams& p) noexcept {
    const float u = x01 * 2.0F - 1.0F;
    const float v = y01 * 2.0F - 1.0F;
    const float z = p.bend * u * u * 0.5F;
    const float cy = std::cos(p.yaw), sy = std::sin(p.yaw);
    const float cx = std::cos(p.pitch), sx = std::sin(p.pitch);
    const float rx = u * cy + z * sy;
    const float rz = -u * sy + z * cy;
    const float ry = v * cx - rz * sx;
    const float rz2 = v * sx + rz * cx;
    const float denom = std::max(0.1F, p.focal + rz2);
    const float k = p.focal / denom;
    const Vec3 n = Vec3{rx * 0.4F, -ry * 0.6F, 1.0F}.normalized();
    const float ndl = std::max(0.0F, n.dot(p.light_dir.normalized()));
    return {rx * k * 0.5F + 0.5F, ry * k * 0.5F + 0.5F,
            p.shade_min + (p.shade_max - p.shade_min) * ndl};
}

} // namespace

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
int snap_offset(float raw_px) noexcept { return static_cast<int>(std::floor(raw_px + 0.5F)); }

float quantize_steps(float v, int steps) noexcept {
    if (steps <= 0) return v;
    const float s = static_cast<float>(steps);
    return std::round(v * s) / s;
}

float quantize_levels(float v01, int levels) noexcept {
    if (levels < 2) return v01;
    const float top = static_cast<float>(levels - 1);
    return std::round(std::clamp(v01, 0.0F, 1.0F) * top) / top;
}

float henyey_greenstein(float cos_theta, float g) noexcept {
    const float g2 = g * g;
    const float denom = 1.0F + g2 - 2.0F * g * cos_theta;
    return (1.0F - g2) / (4.0F * core::kPi * std::pow(std::max(denom, 1e-4F), 1.5F));
}

SkyLut SkyLut::from_layer(const Layer& backplate) {
    SkyLut lut;
    if (backplate.texture == nullptr || !backplate.texture->valid()) return lut;
    const std::uint32_t w = backplate.texture->width();
    const std::uint32_t h = backplate.texture->height();
    lut.rows_.resize(h);
    for (std::uint32_t y = 0; y < h; ++y) {
        Vec3 acc{};
        for (std::uint32_t x = 0; x < w; ++x) {
            acc += color_to_vec(backplate.texture->sample(x, y, backplate.palette));
        }
        lut.rows_[y] = acc / static_cast<float>(w);
    }
    return lut;
}

Vec3 SkyLut::sample(float screen_y01) const noexcept {
    if (rows_.empty()) return {};
    const float fy = std::clamp(screen_y01, 0.0F, 1.0F) * static_cast<float>(rows_.size() - 1);
    const std::size_t y0 = static_cast<std::size_t>(fy);
    const std::size_t y1 = std::min(y0 + 1, rows_.size() - 1);
    const float t = fy - static_cast<float>(y0);
    return rows_[y0] + (rows_[y1] - rows_[y0]) * t;
}

bool validate(const Scene& scene, std::string* error) {
    const auto fail = [&](const char* msg) {
        if (error != nullptr) *error = msg;
        return false;
    };
    if (scene.layers.empty()) return fail("scene has no layers");
    for (const Layer& l : scene.layers) {
        if (l.texture == nullptr || !l.texture->valid()) return fail("layer texture invalid");
        if (!(l.scroll_factor >= 0.0F) || !(l.depth01 >= 0.0F && l.depth01 <= 1.0F)) {
            return fail("layer scroll_factor or depth01 out of range");
        }
    }
    for (const LitSprite& s : scene.sprites) {
        if (s.albedo == nullptr || !s.albedo->valid()) return fail("sprite albedo invalid");
        if (s.normal != nullptr && (!s.normal->valid() || s.normal->width() != s.albedo->width() ||
                                    s.normal->height() != s.albedo->height())) {
            return fail("sprite normal map must match albedo size");
        }
        if (!(s.depth01 > 0.0F && s.depth01 <= 1.0F)) return fail("sprite depth01 out of range");
    }
    for (const PointLight& l : scene.lights) {
        if (!(l.radius > 0.0F)) return fail("light radius must be positive");
    }
    return true;
}

// ---------------------------------------------------------------------------
// Stage 1: multiplane parallax
// ---------------------------------------------------------------------------
GBuffer compose_parallax(const Scene& scene, const Camera& camera, const ParallaxParams& params,
                         std::uint32_t width, std::uint32_t height, CinemaTelemetry& telemetry) {
    GBuffer g{Frame(width, height, Vec3{0.03F, 0.04F, 0.06F}),
              Frame(width, height, Vec3{0.0F, 0.0F, 1.0F}), Plane(width, height, 0.0F)};

    SkyLut sky;
    for (const Layer& l : scene.layers) {
        if (l.backplate) { sky = SkyLut::from_layer(l); break; }
    }

    const float half_w = static_cast<float>(width) * 0.5F;
    const float half_h = static_cast<float>(height) * 0.5F;
    for (const Layer& layer : scene.layers) {
        if (layer.texture == nullptr || !layer.texture->valid()) continue;
        const std::uint32_t tw = layer.texture->width();
        const std::uint32_t th = layer.texture->height();
        const float zoom = std::max(0.01F, 1.0F + (camera.zoom - 1.0F) * layer.scroll_factor);
        const float off_x = static_cast<float>(snap_offset(camera.position_px.x * layer.scroll_factor));
        const float off_y = static_cast<float>(snap_offset(camera.position_px.y * layer.scroll_factor));
        const float atm = (layer.backplate || !sky.valid())
            ? 0.0F
            : quantize_steps(layer.depth01 * params.atmosphere_strength, params.atmosphere_steps);

        const auto coverage = [&](std::int64_t ix, std::int64_t iy) -> float {
            if (ix < 0 || iy < 0 || ix >= static_cast<std::int64_t>(tw) ||
                iy >= static_cast<std::int64_t>(th)) {
                return 0.0F;
            }
            return static_cast<float>(layer.texture->sample(static_cast<std::uint32_t>(ix),
                                                            static_cast<std::uint32_t>(iy),
                                                            layer.palette).a) / 255.0F;
        };

        for (std::uint32_t y = 0; y < height; ++y) {
            // Atmosphere is keyed to SCREEN row, never the layer's local row.
            const Vec3 sky_row = sky.sample(height > 1 ? static_cast<float>(y) /
                                                           static_cast<float>(height - 1) : 0.0F);
            for (std::uint32_t x = 0; x < width; ++x) {
                const float lx = (static_cast<float>(x) + 0.5F - half_w) / zoom +
                                 static_cast<float>(tw) * 0.5F + off_x;
                const float ly = (static_cast<float>(y) + 0.5F - half_h) / zoom +
                                 static_cast<float>(th) * 0.5F + off_y;
                const std::int64_t ix = static_cast<std::int64_t>(std::floor(lx));
                const std::int64_t iy = static_cast<std::int64_t>(std::floor(ly));
                const float alpha = coverage(ix, iy);
                if (alpha <= 0.0F) continue;
                ++telemetry.layer_pixels_sampled;

                const sprites::Color c = layer.texture->sample(
                    static_cast<std::uint32_t>(ix), static_cast<std::uint32_t>(iy), layer.palette);
                Vec3 rgb = color_to_vec(c);
                rgb = rgb + (sky_row - rgb) * atm;

                Vec3& dst = g.albedo.at(x, y);
                dst = dst + (rgb - dst) * alpha;
                dst = {quantize_levels(dst.x, params.color_levels),
                       quantize_levels(dst.y, params.color_levels),
                       quantize_levels(dst.z, params.color_levels)};

                if (alpha >= params.alpha_cutoff) {
                    g.depth.at(x, y) = layer.depth01;
                    const float dax = coverage(ix + 1, iy) - coverage(ix - 1, iy);
                    const float day = coverage(ix, iy + 1) - coverage(ix, iy - 1);
                    g.normal.at(x, y) =
                        Vec3{-dax * params.edge_strength, day * params.edge_strength, 1.0F}
                            .normalized();
                }
            }
        }
    }
    return g;
}

// ---------------------------------------------------------------------------
// Stage 2/3: sprites stamped into the G-buffer
// ---------------------------------------------------------------------------
void stamp_sprites(GBuffer& g, const Scene& scene, const LightingParams&, CinemaTelemetry& telemetry) {
    for (const LitSprite& s : scene.sprites) {
        if (s.albedo == nullptr || !s.albedo->valid()) continue;
        for (std::uint32_t sy = 0; sy < s.albedo->height(); ++sy) {
            for (std::uint32_t sx = 0; sx < s.albedo->width(); ++sx) {
                const sprites::Color a = s.albedo->sample(sx, sy, s.albedo_palette);
                if (a.a < 128) continue;
                const std::int64_t px = static_cast<std::int64_t>(s.x) + sx;
                const std::int64_t py = static_cast<std::int64_t>(s.y) + sy;
                if (px < 0 || py < 0 || px >= static_cast<std::int64_t>(g.albedo.width()) ||
                    py >= static_cast<std::int64_t>(g.albedo.height())) {
                    continue;
                }
                const std::uint32_t ux = static_cast<std::uint32_t>(px);
                const std::uint32_t uy = static_cast<std::uint32_t>(py);
                if (g.depth.at(ux, uy) > s.depth01) continue;  // something nearer already there
                g.albedo.at(ux, uy) = color_to_vec(a);
                g.depth.at(ux, uy) = s.depth01;
                Vec3 n{0.0F, 0.0F, 1.0F};
                if (s.normal != nullptr) {
                    const Vec3 enc = color_to_vec(s.normal->sample(sx, sy, s.normal_palette));
                    n = Vec3{enc.x * 2.0F - 1.0F, enc.y * 2.0F - 1.0F, enc.z * 2.0F - 1.0F}.normalized();
                    if (n.length_sq() < core::kEpsilon) n = Vec3{0.0F, 0.0F, 1.0F};
                }
                g.normal.at(ux, uy) = n;
                ++telemetry.sprite_pixels_stamped;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Stage 4: deferred lighting in high-resolution world space
// ---------------------------------------------------------------------------
Frame light_gbuffer(const GBuffer& g, const std::vector<PointLight>& lights,
                    const LightingParams& lp, CinemaTelemetry& telemetry) {
    Frame out(g.albedo.width(), g.albedo.height());
    const float h = static_cast<float>(g.albedo.height());
    for (std::uint32_t y = 0; y < out.height(); ++y) {
        for (std::uint32_t x = 0; x < out.width(); ++x) {
            const float depth = g.depth.at(x, y);
            const Vec3 albedo = g.albedo.at(x, y);
            if (depth <= 0.0F) {  // sky backplate is emissive
                out.at(x, y) = albedo;
                continue;
            }
            const Vec3 n = g.normal.at(x, y);
            const Vec3 p{static_cast<float>(x) + 0.5F, h - (static_cast<float>(y) + 0.5F),
                         view_z_px((1.0F - depth) * lp.depth_range_m, lp)};
            Vec3 accum = lp.ambient;
            for (const PointLight& l : lights) {
                const Vec3 lp_px{l.position.x, h - l.position.y, view_z_px(l.position.z, lp)};
                const Vec3 d = lp_px - p;
                const float dist = d.length();
                if (dist < core::kEpsilon) continue;
                const float r = l.radius * lp.pixels_per_meter;
                const float atten = 1.0F / (1.0F + (dist / r) * (dist / r));
                const float ndl = std::max(0.0F, n.dot(d / dist));
                const float wrapped = (ndl + lp.wrap) / (1.0F + lp.wrap);
                accum += l.color * (l.intensity * atten * wrapped);
                ++telemetry.light_evaluations;
            }
            out.at(x, y) = hadamard(albedo, accum);
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// Stage 5: raymarched volumetric fog (single scatter + scalar multiple scatter)
// ---------------------------------------------------------------------------
void apply_fog(Frame& image, const Plane& depth, const std::vector<PointLight>& lights,
               const Camera& camera, const LightingParams& lp, const FogParams& fog,
               CinemaTelemetry& telemetry) {
    if (image.empty() || fog.steps == 0) return;
    const float w = static_cast<float>(image.width());
    const float h = static_cast<float>(image.height());
    const float focal_px = (h * 0.5F) / std::tan(camera.vertical_fov() * 0.5F);
    const float sigma0 = fog.density / fog.attenuation_distance_m;

    // Light positions reconstructed at their own depth along the view axis.
    std::vector<Vec3> light_world;
    light_world.reserve(lights.size());
    for (const PointLight& l : lights) {
        light_world.push_back({(l.position.x - w * 0.5F) / focal_px * l.position.z,
                               (h * 0.5F - l.position.y) / focal_px * l.position.z,
                               l.position.z});
    }

    for (std::uint32_t y = 0; y < image.height(); ++y) {
        for (std::uint32_t x = 0; x < image.width(); ++x) {
            const float dist = (1.0F - depth.at(x, y)) * lp.depth_range_m;
            if (dist <= 0.0F) continue;
            const Vec3 ray{(static_cast<float>(x) + 0.5F - w * 0.5F) / focal_px,
                           (h * 0.5F - (static_cast<float>(y) + 0.5F)) / focal_px, 1.0F};
            const Vec3 ray_n = ray.normalized();
            const float dt = dist / static_cast<float>(fog.steps);
            Vec3 scatter{};
            float trans = 1.0F;
            for (std::uint32_t s = 0; s < fog.steps; ++s) {
                const float t = (static_cast<float>(s) + 0.5F) * dt;
                const Vec3 p = ray * t;
                const float height_m = camera.height_m + p.y;
                const float above = std::max(0.0F, height_m - fog.base_height_m);
                const float sigma = sigma0 * std::exp(-above / fog.height_falloff_m);
                Vec3 in = fog.ambient;
                for (std::size_t k = 0; k < lights.size(); ++k) {
                    const Vec3 d = light_world[k] - p;
                    const float len = d.length();
                    if (len < core::kEpsilon) continue;
                    const float cos_t = d.dot(ray_n) / len;
                    const float r = lights[k].radius;
                    const float att = 1.0F / (1.0F + (len / r) * (len / r));
                    const float phase = henyey_greenstein(cos_t, fog.anisotropy);
                    in += lights[k].color * (lights[k].intensity * fog.light_gain * phase * att);
                }
                scatter += in * (fog.multiple_scatter * sigma * trans * dt);
                trans *= std::exp(-sigma * dt);
                ++telemetry.fog_samples;
            }
            Vec3& px = image.at(x, y);
            px = px * trans + scatter;
        }
    }
}

// ---------------------------------------------------------------------------
// Stage 6: anamorphic bloom
// ---------------------------------------------------------------------------
void apply_bloom(Frame& image, const BloomParams& bp, CinemaTelemetry& telemetry) {
    if (image.empty() || bp.radius == 0) return;
    const std::uint32_t w = image.width();
    const std::uint32_t h = image.height();

    Frame bright(w, h);
    for (std::uint32_t y = 0; y < h; ++y) {
        for (std::uint32_t x = 0; x < w; ++x) {
            const Vec3 c = image.at(x, y);
            const float weight = std::clamp((luminance(c) - bp.threshold) /
                                            std::max(1e-4F, 1.0F - bp.threshold), 0.0F, 4.0F);
            bright.at(x, y) = c * weight;
        }
    }

    const float ratio = std::clamp(bp.anamorphic_ratio, 0.0F, 0.99F);
    const std::uint32_t rx = bp.radius;
    const std::uint32_t ry = std::max<std::uint32_t>(
        1, static_cast<std::uint32_t>(std::lround(static_cast<float>(bp.radius) * (1.0F - ratio))));
    const std::vector<float> kx = gaussian_kernel(rx);
    const std::vector<float> ky = gaussian_kernel(ry);

    Frame tmp(w, h);
    for (std::uint32_t y = 0; y < h; ++y) {
        for (std::uint32_t x = 0; x < w; ++x) {
            Vec3 acc{};
            for (std::size_t i = 0; i < kx.size(); ++i) {
                const int sx = static_cast<int>(x) + static_cast<int>(i) - static_cast<int>(rx);
                acc += bright.clamped(sx, static_cast<int>(y)) * kx[i];
            }
            tmp.at(x, y) = acc;
        }
    }
    telemetry.bloom_taps += static_cast<std::uint64_t>(w) * h * kx.size();

    const bool dirt = bp.lens_dirt != nullptr && bp.lens_dirt->width() == w &&
                      bp.lens_dirt->height() == h;
    for (std::uint32_t y = 0; y < h; ++y) {
        for (std::uint32_t x = 0; x < w; ++x) {
            Vec3 acc{};
            for (std::size_t i = 0; i < ky.size(); ++i) {
                const int sy = static_cast<int>(y) + static_cast<int>(i) - static_cast<int>(ry);
                acc += tmp.clamped(static_cast<int>(x), sy) * ky[i];
            }
            Vec3 add = acc * bp.intensity;
            if (dirt) {
                const Vec3 d = bp.lens_dirt->at(x, y);
                add = hadamard(add, Vec3{1.0F, 1.0F, 1.0F} + d * bp.lens_dirt_intensity);
            }
            image.at(x, y) += add;
        }
    }
    telemetry.bloom_taps += static_cast<std::uint64_t>(w) * h * ky.size();
}

// ---------------------------------------------------------------------------
// Stage 7: depth of field (gather, golden-angle disc)
// ---------------------------------------------------------------------------
void apply_dof(Frame& image, const Plane& depth, const LightingParams& lp, const DofParams& dp,
               CinemaTelemetry& telemetry) {
    if (image.empty() || dp.taps == 0) return;
    const Frame src = image;
    const float coc_scale = dp.max_blur_px / (lp.depth_range_m / 3.0F);
    for (std::uint32_t y = 0; y < image.height(); ++y) {
        for (std::uint32_t x = 0; x < image.width(); ++x) {
            const float dist = (1.0F - depth.at(x, y)) * lp.depth_range_m;
            const float outside = std::max(0.0F, std::abs(dist - dp.focus_distance_m) - dp.focal_range_m);
            const float blur = std::min(dp.max_blur_px, outside * coc_scale);
            if (blur < 0.5F) continue;
            Vec3 acc = src.at(x, y);
            for (std::uint32_t k = 0; k < dp.taps; ++k) {
                const float a = static_cast<float>(k) * kGoldenAngle;
                const float r = std::sqrt((static_cast<float>(k) + 0.5F) /
                                          static_cast<float>(dp.taps)) * blur;
                acc += src.bilinear(static_cast<float>(x) + 0.5F + std::cos(a) * r,
                                    static_cast<float>(y) + 0.5F + std::sin(a) * r);
                ++telemetry.dof_taps;
            }
            image.at(x, y) = acc / static_cast<float>(dp.taps + 1U);
        }
    }
}

// ---------------------------------------------------------------------------
// Stage 8: System-G block-mapped surface warp
// ---------------------------------------------------------------------------
Frame apply_system_g(const Frame& source, const SystemGParams& sg, Plane* jacobian,
                     CinemaTelemetry& telemetry) {
    Frame out(source.width(), source.height());
    if (source.empty()) return out;
    const std::uint32_t w = source.width();
    const std::uint32_t h = source.height();
    const std::uint32_t bs = std::max<std::uint32_t>(1, sg.block_size);
    const std::uint32_t bw = (w + bs - 1) / bs;
    const std::uint32_t bh = (h + bs - 1) / bs;
    if (jacobian != nullptr) *jacobian = Plane(bw, bh, 1.0F);

    for (std::uint32_t by = 0; by < bh; ++by) {
        for (std::uint32_t bx = 0; bx < bw; ++bx) {
            const std::uint32_t x0 = bx * bs, y0 = by * bs;
            const std::uint32_t x1 = std::min(x0 + bs, w), y1 = std::min(y0 + bs, h);
            const auto corner = [&](std::uint32_t cx, std::uint32_t cy) {
                return warp_point(static_cast<float>(cx) / static_cast<float>(w),
                                  static_cast<float>(cy) / static_cast<float>(h), sg);
            };
            const WarpSample c00 = corner(x0, y0), c10 = corner(x1, y0);
            const WarpSample c01 = corner(x0, y1), c11 = corner(x1, y1);
            ++telemetry.warp_blocks;

            if (jacobian != nullptr) {
                const float area = 0.5F * std::abs((c00.u * c10.v - c10.u * c00.v) +
                                                   (c10.u * c11.v - c11.u * c10.v) +
                                                   (c11.u * c01.v - c01.u * c11.v) +
                                                   (c01.u * c00.v - c00.u * c01.v));
                const float block_area = (static_cast<float>(x1 - x0) / static_cast<float>(w)) *
                                         (static_cast<float>(y1 - y0) / static_cast<float>(h));
                jacobian->at(bx, by) = block_area > 0.0F ? area / block_area : 1.0F;
            }

            for (std::uint32_t y = y0; y < y1; ++y) {
                const float ty = (static_cast<float>(y) + 0.5F - static_cast<float>(y0)) /
                                 static_cast<float>(y1 - y0);
                for (std::uint32_t x = x0; x < x1; ++x) {
                    const float tx = (static_cast<float>(x) + 0.5F - static_cast<float>(x0)) /
                                     static_cast<float>(x1 - x0);
                    const auto mix = [&](float a, float b, float c, float d) {
                        const float top = a + (b - a) * tx;
                        const float bottom = c + (d - c) * tx;
                        return top + (bottom - top) * ty;
                    };
                    const float u = mix(c00.u, c10.u, c01.u, c11.u);
                    const float v = mix(c00.v, c10.v, c01.v, c11.v);
                    if (u < 0.0F || u > 1.0F || v < 0.0F || v > 1.0F) continue;  // off-surface: black
                    const float shade = mix(c00.shade, c10.shade, c01.shade, c11.shade);
                    out.at(x, y) = source.bilinear(u * static_cast<float>(w),
                                                   v * static_cast<float>(h)) * shade;
                }
            }
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// Stage 9: grain + highlight shoulder
// ---------------------------------------------------------------------------
void apply_grain(Frame& image, const GrainParams& gp, std::uint32_t frame_index,
                 CinemaTelemetry& telemetry) {
    for (std::uint32_t y = 0; y < image.height(); ++y) {
        for (std::uint32_t x = 0; x < image.width(); ++x) {
            const float n = hash01(x, y, gp.seed ^ (frame_index * 0x9E3779B1U)) - 0.5F;
            image.at(x, y) += Vec3(n * gp.intensity);
            ++telemetry.grain_pixels;
        }
    }
}

void apply_shoulder(Frame& image) noexcept {
    const auto shoulder = [](float c) {
        if (c <= 0.0F) return 0.0F;
        if (c <= 0.8F) return c;
        return 0.8F + 0.2F * std::tanh((c - 0.8F) / 0.2F);
    };
    for (std::uint32_t y = 0; y < image.height(); ++y) {
        for (std::uint32_t x = 0; x < image.width(); ++x) {
            Vec3& c = image.at(x, y);
            c = {shoulder(c.x), shoulder(c.y), shoulder(c.z)};
        }
    }
}

// ---------------------------------------------------------------------------
// Orchestrator
// ---------------------------------------------------------------------------
bool render(const Scene& scene, const Camera& camera, const CinemaParams& params,
            std::uint32_t width, std::uint32_t height, CinemaResult& out, std::string* error) {
    if (width == 0 || height == 0 || width > kMaxDimension || height > kMaxDimension) {
        if (error != nullptr) *error = "output dimensions out of range";
        return false;
    }
    if (!validate(scene, error)) return false;

    out = CinemaResult{};
    CinemaTelemetry& t = out.telemetry;

    GBuffer g = compose_parallax(scene, camera, params.parallax, width, height, t);
    out.stages[0] = g.albedo;
    stamp_sprites(g, scene, params.lighting, t);

    Frame depth_vis(width, height);
    Frame normal_vis(width, height);
    for (std::uint32_t y = 0; y < height; ++y) {
        for (std::uint32_t x = 0; x < width; ++x) {
            depth_vis.at(x, y) = Vec3(g.depth.at(x, y));
            const Vec3 n = g.normal.at(x, y);
            normal_vis.at(x, y) = {n.x * 0.5F + 0.5F, n.y * 0.5F + 0.5F, n.z * 0.5F + 0.5F};
        }
    }
    out.stages[1] = std::move(depth_vis);
    out.stages[2] = std::move(normal_vis);

    Frame image = light_gbuffer(g, scene.lights, params.lighting, t);
    out.stages[3] = image;

    if (params.enable_fog) {
        apply_fog(image, g.depth, scene.lights, camera, params.lighting, params.fog, t);
    }
    out.stages[4] = image;

    if (params.enable_bloom) apply_bloom(image, params.bloom, t);
    out.stages[5] = image;

    if (params.enable_dof) apply_dof(image, g.depth, params.lighting, params.dof, t);
    out.stages[6] = image;

    if (params.enable_system_g) {
        image = apply_system_g(image, params.system_g, &out.system_g_jacobian, t);
    }
    out.stages[7] = image;

    if (params.enable_grain) apply_grain(image, params.grain, params.frame_index, t);
    apply_shoulder(image);
    out.stages[8] = std::move(image);
    return true;
}

// ---------------------------------------------------------------------------
// I/O
// ---------------------------------------------------------------------------
bool to_surface(const Frame& frame, sprites::SpriteSurface& surface) {
    if (frame.empty() || !surface.resize(frame.width(), frame.height())) return false;
    std::vector<sprites::Color> px(frame.size());
    for (std::size_t i = 0; i < px.size(); ++i) {
        const Vec3 c = frame.data()[i];
        px[i] = {to_byte(c.x), to_byte(c.y), to_byte(c.z), 255};
    }
    const sprites::SpriteTexture tex = sprites::SpriteTexture::rgba(frame.width(), frame.height(), px);
    if (!tex.valid()) return false;
    sprites::SpriteRenderer renderer(surface);
    renderer.begin_frame();
    sprites::Sprite s;
    s.texture = &tex;
    s.blend = sprites::BlendMode::Opaque;
    return renderer.submit(s) && renderer.flush();
}

Frame from_surface(const sprites::SpriteSurface& surface) {
    Frame f(surface.width(), surface.height());
    for (std::uint32_t y = 0; y < f.height(); ++y) {
        for (std::uint32_t x = 0; x < f.width(); ++x) f.at(x, y) = color_to_vec(surface.pixel(x, y));
    }
    return f;
}

bool write_ppm(const Frame& frame, const std::string& path) {
    if (frame.empty()) return false;
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (f == nullptr) return false;
    std::fprintf(f, "P6\n%u %u\n255\n", frame.width(), frame.height());
    bool ok = true;
    for (std::size_t i = 0; i < frame.size() && ok; ++i) {
        const Vec3 c = frame.data()[i];
        const std::uint8_t rgb[3] = {to_byte(c.x), to_byte(c.y), to_byte(c.z)};
        ok = std::fwrite(rgb, 1, 3, f) == 3;
    }
    return std::fclose(f) == 0 && ok;
}

std::uint64_t frame_hash(const Frame& frame) noexcept {
    std::uint64_t h = 1469598103934665603ULL;
    for (std::size_t i = 0; i < frame.size(); ++i) {
        const Vec3 c = frame.data()[i];
        for (const std::uint8_t b : {to_byte(c.x), to_byte(c.y), to_byte(c.z)}) {
            h = (h ^ b) * 1099511628211ULL;
        }
    }
    return h;
}

// ---------------------------------------------------------------------------
// Procedural plates
// ---------------------------------------------------------------------------
std::vector<sprites::Color> generate_plate(const PlateSpec& spec) {
    const std::uint32_t w = spec.width, h = spec.height;
    std::vector<sprites::Color> px(static_cast<std::size_t>(w) * h, sprites::Color{0, 0, 0, 0});
    if (w == 0 || h == 0) return px;
    const auto put = [&](std::uint32_t x, std::uint32_t y, const Vec3& c) {
        px[static_cast<std::size_t>(y) * w + x] = {to_byte(c.x), to_byte(c.y), to_byte(c.z), 255};
    };

    if (spec.sky) {
        for (std::uint32_t y = 0; y < h; ++y) {
            const float t = static_cast<float>(y) / static_cast<float>(h);
            const Vec3 c = hsv_to_rgb(spec.hue_base + spec.hue_drift * t, spec.saturation,
                                      spec.value_bottom + (spec.value_top - spec.value_bottom) * t);
            for (std::uint32_t x = 0; x < w; ++x) put(x, y, c);
        }
        if (spec.moon) {
            const float cx = static_cast<float>(w) * 0.78F, cy = static_cast<float>(h) * 0.18F;
            const float r = std::max(8.0F, static_cast<float>(h) / 14.0F);
            for (std::uint32_t y = 0; y < h; ++y) {
                for (std::uint32_t x = 0; x < w; ++x) {
                    const float dx = static_cast<float>(x) - cx, dy = static_cast<float>(y) - cy;
                    const float ox = dx - r * 0.45F;  // second disc carves the crescent
                    const bool in_disc = dx * dx + dy * dy < r * r;
                    const bool in_cut = ox * ox + dy * dy < r * r * 0.85F;
                    if (in_disc && !in_cut) put(x, y, {1.0F, 0.95F, 0.78F});
                }
            }
        }
        return px;
    }

    std::vector<float> ridge(w);
    for (std::uint32_t x = 0; x < w; ++x) {
        float sum = 0.0F, amp = 1.0F, norm = 0.0F;
        float nx = static_cast<float>(x) / static_cast<float>(w) * spec.noise_frequency;
        for (std::uint32_t o = 0; o < spec.octaves; ++o) {
            sum += value_noise_2d(spec.seed, nx, static_cast<float>(o) * 17.0F) * amp;
            norm += amp;
            amp *= 0.5F;
            nx *= 2.0F;
        }
        const float v = norm > 0.0F ? sum / norm : 0.5F;
        ridge[x] = (1.0F - spec.height01 * (0.6F + 0.4F * v)) * static_cast<float>(h);
    }
    for (std::uint32_t x = 0; x < w; ++x) {
        const std::uint32_t top = static_cast<std::uint32_t>(std::clamp(ridge[x], 0.0F, static_cast<float>(h - 1)));
        for (std::uint32_t y = top; y < h; ++y) {
            const float t = static_cast<float>(y - top) / static_cast<float>(std::max<std::uint32_t>(1, h - top));
            const float stroke = 0.85F + 0.30F * value_noise_2d(spec.seed ^ 0x51ED27U,
                                                                static_cast<float>(x) * 0.015F,
                                                                static_cast<float>(y) * 0.6F);
            const float value = (spec.value_top + (spec.value_bottom - spec.value_top) * t) * stroke;
            put(x, y, hsv_to_rgb(spec.hue_base + spec.hue_drift * t, spec.saturation,
                                 std::clamp(value, 0.0F, 1.0F)));
        }
    }
    return px;
}

} // namespace engine::cinema
