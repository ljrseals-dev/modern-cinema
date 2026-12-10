#include "engine/cinema/cinema.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

using namespace engine::cinema;
using engine::sprites::Color;
using engine::sprites::SpriteSurface;
using engine::sprites::SpriteTexture;

namespace {

bool near(float a, float b, float eps = 1e-3F) { return std::abs(a - b) <= eps; }

SpriteTexture solid(std::uint32_t w, std::uint32_t h, Color c) {
    return SpriteTexture::rgba(w, h, std::vector<Color>(static_cast<std::size_t>(w) * h, c));
}

// Left half red, right half blue, fully opaque.
SpriteTexture split_texture(std::uint32_t w, std::uint32_t h) {
    std::vector<Color> px(static_cast<std::size_t>(w) * h);
    for (std::uint32_t y = 0; y < h; ++y) {
        for (std::uint32_t x = 0; x < w; ++x) {
            px[static_cast<std::size_t>(y) * w + x] =
                x < w / 2 ? Color{255, 0, 0, 255} : Color{0, 0, 255, 255};
        }
    }
    return SpriteTexture::rgba(w, h, px);
}

Layer layer_of(const SpriteTexture& t, float scroll, float depth, bool back = false) {
    Layer l;
    l.texture = &t;
    l.scroll_factor = scroll;
    l.depth01 = depth;
    l.backplate = back;
    return l;
}

float total_energy(const Frame& f) {
    float s = 0.0F;
    for (std::size_t i = 0; i < f.size(); ++i) s += f.data()[i].x + f.data()[i].y + f.data()[i].z;
    return s;
}

} // namespace

int main() {
    // --- Pure helpers ---------------------------------------------------------
    assert(snap_offset(0.4F) == 0);
    assert(snap_offset(0.5F) == 1);
    assert(snap_offset(-0.5F) == 0);
    assert(snap_offset(-0.6F) == -1);
    assert(near(quantize_steps(0.5F, 12), 0.5F));
    assert(near(quantize_steps(0.04F, 12), 0.0F));
    assert(near(quantize_steps(0.05F, 12), 0.0833F, 0.001F));
    assert(near(quantize_levels(1.0F, 24), 1.0F));
    assert(near(quantize_levels(0.0F, 24), 0.0F));
    assert(near(quantize_levels(0.5F, 24) * 23.0F, std::round(quantize_levels(0.5F, 24) * 23.0F)));

    const float fwd = henyey_greenstein(1.0F, 0.55F);
    const float back = henyey_greenstein(-1.0F, 0.55F);
    assert(fwd > back * 10.0F);
    float integral = 0.0F;  // phase function integrates to 1 over the sphere
    constexpr int kSteps = 4000;
    for (int i = 0; i < kSteps; ++i) {
        const float c = -1.0F + (static_cast<float>(i) + 0.5F) * 2.0F / static_cast<float>(kSteps);
        integral += henyey_greenstein(c, 0.55F) * 2.0F * engine::core::kPi * 2.0F /
                    static_cast<float>(kSteps);
    }
    assert(near(integral, 1.0F, 1e-2F));

    // --- Validation -----------------------------------------------------------
    std::string error;
    Scene empty_scene;
    assert(!validate(empty_scene, &error) && !error.empty());
    CinemaResult unused;
    assert(!render(empty_scene, Camera{}, CinemaParams{}, 8, 8, unused, &error));

    // --- Sky LUT samples by screen row ---------------------------------------
    std::vector<Color> sky_px(4 * 2);
    for (std::uint32_t x = 0; x < 4; ++x) { sky_px[x] = {0, 0, 0, 255}; sky_px[4 + x] = {255, 255, 255, 255}; }
    const SpriteTexture sky_tex = SpriteTexture::rgba(4, 2, sky_px);
    const SkyLut lut = SkyLut::from_layer(layer_of(sky_tex, 0.03F, 0.0F, true));
    assert(lut.valid());
    assert(near(lut.sample(0.0F).x, 0.0F) && near(lut.sample(1.0F).x, 1.0F));
    assert(near(lut.sample(0.5F).x, 0.5F));

    // --- Parallax: texel snapping, per-layer scroll, depth-scaled zoom --------
    const SpriteTexture plate = split_texture(16, 8);
    ParallaxParams pp;
    pp.color_levels = 0;  // disable palette quantisation for exact colour checks
    {
        Scene s;
        s.layers = {layer_of(plate, 1.0F, 0.9F)};
        CinemaTelemetry t;
        const GBuffer g0 = compose_parallax(s, Camera{}, pp, 16, 8, t);
        assert(near(g0.albedo.at(7, 0).x, 1.0F) && near(g0.albedo.at(8, 0).z, 1.0F));
        Camera cam;
        cam.position_px = {3.0F, 0.0F};  // scroll 1.0 -> content slides left by 3
        const GBuffer g1 = compose_parallax(s, cam, pp, 16, 8, t);
        assert(near(g1.albedo.at(4, 0).x, 1.0F) && near(g1.albedo.at(5, 0).z, 1.0F));
        s.layers[0].scroll_factor = 0.5F;  // 3 * 0.5 = 1.5 -> snaps to 2
        const GBuffer g2 = compose_parallax(s, cam, pp, 16, 8, t);
        assert(near(g2.albedo.at(5, 0).x, 1.0F) && near(g2.albedo.at(6, 0).z, 1.0F));
        assert(near(g2.depth.at(0, 0), 0.9F));

        // Zoom coupling: scroll 0 layers ignore zoom entirely.
        s.layers[0].scroll_factor = 0.0F;
        cam.position_px = {};
        cam.zoom = 2.0F;
        const GBuffer g3 = compose_parallax(s, cam, pp, 16, 8, t);
        assert(near(g3.albedo.at(7, 0).x, 1.0F) && near(g3.albedo.at(8, 0).z, 1.0F));
    }

    // --- Alpha-edge normals ---------------------------------------------------
    {
        std::vector<Color> px(8 * 8, Color{0, 0, 0, 0});
        for (std::uint32_t y = 4; y < 8; ++y)
            for (std::uint32_t x = 0; x < 8; ++x) px[static_cast<std::size_t>(y) * 8 + x] = {200, 200, 200, 255};
        const SpriteTexture ridge = SpriteTexture::rgba(8, 8, px);
        Scene s;
        s.layers = {layer_of(ridge, 1.0F, 0.8F)};
        CinemaTelemetry t;
        const GBuffer g = compose_parallax(s, Camera{}, pp, 8, 8, t);
        assert(g.normal.at(3, 4).y > 0.3F);              // top edge faces up
        assert(near(g.normal.at(3, 6).z, 1.0F, 1e-3F));  // interior faces the viewer
        assert(near(g.depth.at(3, 1), 0.0F));            // transparent region has no depth
    }

    // --- Lighting: a nearer light brightens, sky stays emissive ---------------
    {
        GBuffer g{Frame(4, 4, Vec3{0.5F, 0.5F, 0.5F}), Frame(4, 4, Vec3{0.0F, 0.0F, 1.0F}),
                  Plane(4, 4, 0.8F)};
        g.depth.at(0, 0) = 0.0F;
        const LightingParams lp;
        CinemaTelemetry t;
        const Frame dark = light_gbuffer(g, {}, lp, t);
        PointLight lamp;
        lamp.position = {2.0F, 2.0F, 2.0F};
        lamp.intensity = 2.0F;
        const Frame lit = light_gbuffer(g, {lamp}, lp, t);
        assert(lit.at(2, 2).x > dark.at(2, 2).x);
        assert(near(lit.at(0, 0).x, 0.5F) && near(dark.at(0, 0).x, 0.5F));
        assert(t.light_evaluations == 15);
    }

    // --- Fog: far pixels pick up haze, near pixels are untouched -------------
    {
        const Camera cam;
        const LightingParams lp;
        FogParams fp;
        Frame img(8, 8, Vec3{0.2F, 0.2F, 0.2F});
        Plane far_depth(8, 8, 0.0F), near_depth(8, 8, 1.0F);
        CinemaTelemetry t;
        Frame a = img;
        apply_fog(a, near_depth, {}, cam, lp, fp, t);
        assert(near(a.at(4, 4).x, 0.2F));
        apply_fog(a, far_depth, {}, cam, lp, fp, t);
        assert(a.at(4, 4).x != 0.2F);
        assert(t.fog_samples == 8ULL * 8ULL * fp.steps);
        // A lamp straight ahead adds forward-scattered light on the lamp's own pixel.
        PointLight lamp;
        lamp.position = {4.0F, 4.0F, 4.0F};
        Frame b = img, c = img;
        apply_fog(b, far_depth, {}, cam, lp, fp, t);
        apply_fog(c, far_depth, {lamp}, cam, lp, fp, t);
        assert(c.at(4, 4).x > b.at(4, 4).x);
    }

    // --- Bloom: energy added, streak is wider than tall (anamorphic) ----------
    {
        Frame img(65, 65, Vec3{0.0F, 0.0F, 0.0F});
        img.at(32, 32) = {4.0F, 4.0F, 4.0F};
        BloomParams bp;
        bp.radius = 16;
        bp.anamorphic_ratio = 0.85F;
        CinemaTelemetry t;
        const float before = total_energy(img);
        apply_bloom(img, bp, t);
        assert(total_energy(img) > before);
        assert(img.at(32 + 10, 32).x > img.at(32, 32 + 10).x);
        assert(t.bloom_taps > 0);
        Frame dim(8, 8, Vec3{0.1F, 0.1F, 0.1F});
        apply_bloom(dim, bp, t);
        assert(near(dim.at(4, 4).x, 0.1F));  // below threshold: untouched
    }

    // --- DOF: in-focus pixels unchanged, defocused checker is smoothed --------
    {
        Frame checker(16, 16);
        for (std::uint32_t y = 0; y < 16; ++y)
            for (std::uint32_t x = 0; x < 16; ++x)
                checker.at(x, y) = Vec3(((x + y) & 1U) != 0U ? 1.0F : 0.0F);
        const LightingParams lp;
        DofParams dp;
        CinemaTelemetry t;
        Frame in_focus = checker;
        apply_dof(in_focus, Plane(16, 16, 0.85F), lp, dp, t);
        assert(near(in_focus.at(5, 5).x, checker.at(5, 5).x));
        Frame blurred = checker;
        apply_dof(blurred, Plane(16, 16, 0.0F), lp, dp, t);
        assert(std::abs(blurred.at(8, 8).x - 0.5F) < std::abs(checker.at(8, 8).x - 0.5F));
        assert(t.dof_taps > 0);
    }

    // --- System-G: neutral params are the identity; Jacobian reports distortion
    {
        Frame ramp(32, 16);
        for (std::uint32_t y = 0; y < 16; ++y)
            for (std::uint32_t x = 0; x < 32; ++x)
                ramp.at(x, y) = Vec3(static_cast<float>(x) / 31.0F);
        SystemGParams sg;
        sg.bend = 0.0F; sg.yaw = 0.0F; sg.pitch = 0.0F;
        sg.shade_min = 1.0F; sg.shade_max = 1.0F;
        Plane jac;
        CinemaTelemetry t;
        const Frame same = apply_system_g(ramp, sg, &jac, t);
        assert(near(same.at(10, 8).x, ramp.at(10, 8).x, 0.05F));
        assert(jac.width() == 4 && jac.height() == 2 && near(jac.at(1, 1), 1.0F, 1e-3F));
        assert(t.warp_blocks == 8);
        SystemGParams curved;
        const Frame warped = apply_system_g(ramp, curved, &jac, t);
        bool distorted = false;
        for (std::size_t i = 0; i < jac.size(); ++i) distorted |= std::abs(jac.data()[i] - 1.0F) > 0.02F;
        assert(distorted);
        assert(warped.width() == ramp.width() && warped.height() == ramp.height());
    }

    // --- Grain: deterministic, zero-mean, frame-animated ----------------------
    {
        Frame a(64, 64, Vec3{0.5F, 0.5F, 0.5F}), b = a, c = a;
        GrainParams gp;
        CinemaTelemetry t;
        apply_grain(a, gp, 0, t);
        apply_grain(b, gp, 0, t);
        apply_grain(c, gp, 1, t);
        assert(frame_hash(a) == frame_hash(b) && frame_hash(a) != frame_hash(c));
        float mean = 0.0F;
        for (std::size_t i = 0; i < a.size(); ++i) mean += a.data()[i].x;
        assert(near(mean / static_cast<float>(a.size()), 0.5F, 0.01F));
        Frame hot(2, 1, Vec3{2.0F, 0.5F, -1.0F});
        apply_shoulder(hot);
        assert(hot.at(0, 0).x <= 1.0F && near(hot.at(0, 0).y, 0.5F) && near(hot.at(0, 0).z, 0.0F));
    }

    // --- Surface round trip and I/O ------------------------------------------
    {
        Frame f(3, 2);
        f.at(0, 0) = {1.0F, 0.0F, 0.0F}; f.at(1, 0) = {0.0F, 1.0F, 0.0F}; f.at(2, 1) = {0.2F, 0.4F, 0.6F};
        SpriteSurface surface;
        assert(to_surface(f, surface));
        const Frame back_frame = from_surface(surface);
        assert(near(back_frame.at(1, 0).y, 1.0F) && near(back_frame.at(2, 1).z, 0.6F, 1.0F / 255.0F));
        assert(!to_surface(Frame{}, surface));
    }

    // --- Plates ---------------------------------------------------------------
    {
        PlateSpec ridge_spec;
        ridge_spec.width = 64; ridge_spec.height = 32; ridge_spec.seed = 7;
        const std::vector<Color> a = generate_plate(ridge_spec);
        const std::vector<Color> b = generate_plate(ridge_spec);
        assert(a.size() == 64U * 32U && a == b);
        assert(a[0].a == 0 && a[a.size() - 1].a == 255);  // transparent above, opaque below
        PlateSpec sky_spec = ridge_spec;
        sky_spec.sky = true; sky_spec.moon = true;
        const std::vector<Color> sky_plate = generate_plate(sky_spec);
        for (const Color& c : sky_plate) assert(c.a == 255);
    }

    // --- Full pipeline: 9 ordered stages, deterministic, telemetry populated --
    {
        PlateSpec sky_spec; sky_spec.width = 96; sky_spec.height = 54; sky_spec.sky = true;
        sky_spec.moon = true; sky_spec.hue_base = 0.6F; sky_spec.value_top = 0.7F; sky_spec.value_bottom = 0.2F;
        PlateSpec ridge_spec = sky_spec; ridge_spec.sky = false; ridge_spec.moon = false;
        ridge_spec.hue_base = 0.5F; ridge_spec.seed = 22;
        const SpriteTexture sky = SpriteTexture::rgba(96, 54, generate_plate(sky_spec));
        const SpriteTexture ridge = SpriteTexture::rgba(96, 54, generate_plate(ridge_spec));
        const SpriteTexture post = solid(4, 12, Color{180, 150, 90, 255});

        Scene scene;
        scene.layers = {layer_of(sky, 0.03F, 0.0F, true), layer_of(ridge, 0.38F, 0.6F)};
        LitSprite sprite;
        sprite.albedo = &post; sprite.x = 40; sprite.y = 30; sprite.depth01 = 0.85F;
        scene.sprites = {sprite};
        PointLight lamp;
        lamp.position = {42.0F, 30.0F, 3.0F}; lamp.color = {1.0F, 0.85F, 0.6F}; lamp.intensity = 1.2F;
        scene.lights = {lamp};

        const CinemaParams params = CinemaParams::modern_cinema();
        CinemaResult r1, r2;
        assert(render(scene, Camera{}, params, 96, 54, r1, &error));
        assert(render(scene, Camera{}, params, 96, 54, r2, &error));
        for (std::size_t i = 0; i < kStageCount; ++i) {
            assert(!r1.stages[i].empty());
            assert(frame_hash(r1.stages[i]) == frame_hash(r2.stages[i]));
        }
        assert(kStageNames[0] == "composite" && kStageNames[kStageCount - 1] == "final");
        assert(r1.telemetry.sprite_pixels_stamped == 4U * 12U);
        assert(r1.telemetry.fog_samples > 0 && r1.telemetry.bloom_taps > 0 && r1.telemetry.warp_blocks > 0);
        assert(frame_hash(r1.stages[3]) != frame_hash(r1.stages[0]));  // lighting changed the image
        assert(frame_hash(r1.stages[4]) != frame_hash(r1.stages[3]));  // fog changed the image

        CinemaParams off = params;
        off.enable_fog = off.enable_bloom = off.enable_dof = off.enable_system_g = off.enable_grain = false;
        CinemaResult r3;
        assert(render(scene, Camera{}, off, 96, 54, r3, &error));
        assert(frame_hash(r3.stages[4]) == frame_hash(r3.stages[3]));
        assert(r3.telemetry.fog_samples == 0 && r3.telemetry.grain_pixels == 0);

        Scene bad = scene;
        bad.sprites[0].depth01 = 0.0F;
        assert(!render(bad, Camera{}, params, 96, 54, r3, &error));
        assert(!render(scene, Camera{}, params, 0, 54, r3, &error));
    }

    std::cout << "CINEMA_PASS\n";
    return 0;
}
