// Headless Modern Cinema scene: procedural plates + a normal-mapped lamp post
// rendered through the full nine-stage pipeline. Writes one PPM per stage.
//
// usage: engine_cinema_scene [output_dir]
#include "engine/cinema/cinema.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace engine::cinema;
using engine::sprites::Color;
using engine::sprites::SpriteTexture;

namespace {

constexpr std::uint32_t kW = 640;
constexpr std::uint32_t kH = 360;
constexpr std::uint32_t kPlateW = 1024;

// Plates are wider than the screen so panning never exposes a layer edge.
SpriteTexture make_plate(PlateSpec spec) {
    spec.width = kPlateW;
    spec.height = kH;
    return SpriteTexture::rgba(spec.width, spec.height, generate_plate(spec));
}

// 16x80 lamp: glowing lantern on top, cylindrical post below.
void make_lamp(SpriteTexture& albedo, SpriteTexture& normal) {
    constexpr std::uint32_t w = 16, h = 80;
    std::vector<Color> a(static_cast<std::size_t>(w) * h, Color{0, 0, 0, 0});
    std::vector<Color> n(a.size(), Color{128, 128, 255, 255});
    for (std::uint32_t y = 0; y < h; ++y) {
        for (std::uint32_t x = 0; x < w; ++x) {
            const std::size_t i = static_cast<std::size_t>(y) * w + x;
            if (y < 16 && x >= 1 && x < 15) {
                a[i] = {255, 224, 150, 255};  // lantern body
            } else if (y >= 16 && x >= 6 && x < 10) {
                a[i] = {58, 44, 34, 255};     // wooden post
                const float t = (static_cast<float>(x - 6) + 0.5F) / 4.0F * 2.0F - 1.0F;
                const float nz = std::sqrt(std::max(0.0F, 1.0F - t * t));
                n[i] = {static_cast<std::uint8_t>((t * 0.5F + 0.5F) * 255.0F), 128,
                        static_cast<std::uint8_t>((nz * 0.5F + 0.5F) * 255.0F), 255};
            }
        }
    }
    albedo = SpriteTexture::rgba(w, h, a);
    normal = SpriteTexture::rgba(w, h, n);
}

} // namespace

int main(int argc, char** argv) {
    const std::string dir = argc > 1 ? std::string(argv[1]) + "/" : std::string();

    PlateSpec sky; sky.sky = true; sky.moon = true; sky.seed = 11; sky.hue_base = 0.62F;
    sky.hue_drift = 0.43F; sky.saturation = 0.55F; sky.value_bottom = 0.22F; sky.value_top = 0.80F;
    PlateSpec far_ridge; far_ridge.seed = 22; far_ridge.height01 = 0.55F; far_ridge.hue_base = 0.58F;
    far_ridge.hue_drift = 0.08F; far_ridge.value_top = 0.45F; far_ridge.value_bottom = 0.18F;
    far_ridge.noise_frequency = 2.0F;
    PlateSpec mid_ridge; mid_ridge.seed = 33; mid_ridge.height01 = 0.45F; mid_ridge.hue_base = 0.30F;
    mid_ridge.hue_drift = 0.12F; mid_ridge.value_top = 0.35F; mid_ridge.value_bottom = 0.10F;
    mid_ridge.noise_frequency = 3.5F;
    PlateSpec ground; ground.seed = 44; ground.height01 = 0.30F; ground.hue_base = 0.09F;
    ground.hue_drift = 0.10F; ground.value_top = 0.38F; ground.value_bottom = 0.12F;
    ground.noise_frequency = 1.5F;
    PlateSpec frame_fg; frame_fg.seed = 55; frame_fg.height01 = 0.14F; frame_fg.hue_base = 0.08F;
    frame_fg.value_top = 0.12F; frame_fg.value_bottom = 0.04F; frame_fg.noise_frequency = 6.0F;

    const SpriteTexture t_sky = make_plate(sky), t_far = make_plate(far_ridge),
                        t_mid = make_plate(mid_ridge), t_ground = make_plate(ground),
                        t_fg = make_plate(frame_fg);
    SpriteTexture lamp_albedo, lamp_normal;
    make_lamp(lamp_albedo, lamp_normal);

    const auto layer = [](const SpriteTexture& t, float scroll, float depth, bool back) {
        Layer l; l.texture = &t; l.scroll_factor = scroll; l.depth01 = depth; l.backplate = back;
        return l;
    };
    Scene scene;
    scene.layers = {layer(t_sky, 0.03F, 0.00F, true), layer(t_far, 0.14F, 0.30F, false),
                    layer(t_mid, 0.38F, 0.60F, false), layer(t_ground, 1.00F, 0.85F, false),
                    layer(t_fg, 1.38F, 1.00F, false)};

    LitSprite lamp;
    lamp.albedo = &lamp_albedo; lamp.normal = &lamp_normal;
    lamp.x = 440; lamp.y = 150; lamp.depth01 = 0.85F;
    scene.sprites = {lamp};

    PointLight lantern;
    lantern.position = {448.0F, 158.0F, 3.4F};
    lantern.color = {1.0F, 0.80F, 0.50F};
    lantern.intensity = 1.6F;
    lantern.radius = 10.0F;
    scene.lights = {lantern};

    Camera camera;
    camera.position_px = {120.0F, 0.0F};
    CinemaParams params = CinemaParams::modern_cinema();

    CinemaResult result, repeat;
    std::string error;
    if (!render(scene, camera, params, kW, kH, result, &error) ||
        !render(scene, camera, params, kW, kH, repeat, &error)) {
        std::fprintf(stderr, "render failed: %s\n", error.c_str());
        return 1;
    }
    for (std::size_t i = 0; i < kStageCount; ++i) {
        if (frame_hash(result.stages[i]) != frame_hash(repeat.stages[i])) {
            std::fprintf(stderr, "non-deterministic stage: %s\n", std::string(kStageNames[i]).c_str());
            return 1;
        }
        char name[64];
        std::snprintf(name, sizeof(name), "cinema_%02zu_%s.ppm", i + 1,
                      std::string(kStageNames[i]).c_str());
        if (!write_ppm(result.stages[i], dir + name)) {
            std::fprintf(stderr, "cannot write %s\n", name);
            return 1;
        }
    }

    const CinemaTelemetry& t = result.telemetry;
    std::printf("stage,hash\n");
    for (std::size_t i = 0; i < kStageCount; ++i) {
        std::printf("%s,%016llx\n", std::string(kStageNames[i]).c_str(),
                    static_cast<unsigned long long>(frame_hash(result.stages[i])));
    }
    std::printf("layer_pixels,sprite_pixels,light_evals,fog_samples,bloom_taps,dof_taps,warp_blocks\n");
    std::printf("%llu,%llu,%llu,%llu,%llu,%llu,%llu\n",
                static_cast<unsigned long long>(t.layer_pixels_sampled),
                static_cast<unsigned long long>(t.sprite_pixels_stamped),
                static_cast<unsigned long long>(t.light_evaluations),
                static_cast<unsigned long long>(t.fog_samples),
                static_cast<unsigned long long>(t.bloom_taps),
                static_cast<unsigned long long>(t.dof_taps),
                static_cast<unsigned long long>(t.warp_blocks));
    std::printf("CINEMA_SCENE_PASS\n");
    return 0;
}
