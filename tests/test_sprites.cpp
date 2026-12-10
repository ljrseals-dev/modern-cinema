#include "engine/sprites/sprite.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

using namespace engine::sprites;

int main() {
    Palette palette{};
    palette.colors[1] = {255, 0, 0, 255};
    palette.colors[2] = {0, 255, 0, 128};
    palette.colors[3] = {0, 0, 255, 255};

    Palette cycled = palette;
    PaletteCycle cycle;
    assert(!cycle.configure(0, 3, 50));
    assert(cycle.configure(1, 3, 50));
    assert(cycle.advance(cycled, 49) == 0);
    assert(cycle.advance(cycled, 51) == 2);
    assert((cycled.colors[1] == Color{0, 255, 0, 128}));
    assert((cycled.colors[2] == Color{0, 0, 255, 255}));
    assert((cycled.colors[3] == Color{255, 0, 0, 255}));

    const std::array<std::uint8_t, 2> packed{0x10, 0x21};
    const SpriteTexture indexed = SpriteTexture::indexed4(2, 2, packed);
    assert(indexed.valid());
    assert(indexed.format() == PixelFormat::Indexed4);
    assert(indexed.sample(0, 0, &palette).a == 0);
    assert(indexed.sample(1, 0, &palette) == palette.colors[1]);

    const std::array<Color, 4> source_art{{
        {250, 8, 12, 255}, {0, 0, 0, 0},
        {12, 245, 24, 255}, {10, 20, 250, 255}
    }};
    Palette character_palette{};
    character_palette.colors[1] = {255, 0, 0, 255};
    character_palette.colors[2] = {0, 255, 0, 255};
    character_palette.colors[3] = {0, 0, 255, 255};
    SpriteBakeSettings bake;
    bake.saturation = 1.0F;
    bake.contrast = 1.0F;
    bake.sharpen = 0.0F;
    bake.ordered_dither = false;
    const SpriteTexture baked = SpriteTexture::bake_indexed4(2, 2, source_art, character_palette, bake);
    assert(baked.valid());
    assert(baked.format() == PixelFormat::Indexed4);
    assert(baked.sample(0, 0, &character_palette) == character_palette.colors[1]);
    assert(baked.sample(1, 0, &character_palette).a == 0);
    assert(baked.sample(0, 1, &character_palette) == character_palette.colors[2]);
    assert(baked.sample(1, 1, &character_palette) == character_palette.colors[3]);

    SpriteAtlas atlas;
    assert(atlas.add({"hero.idle.0", {0, 0, 2, 2}}));
    assert(atlas.find("hero.idle.0") != nullptr);
    assert(atlas.find("missing") == nullptr);
    assert(!atlas.add({"hero.idle.0", {0, 0, 2, 2}}));

    SpriteAnimation animation;
    assert(animation.set_frames({
        {{0, 0, 2, 2}, 80, 0},
        {{2, 0, 2, 2}, 120, 7},
        {{4, 0, 2, 2}, 100, 8}
    }, true));
    assert(animation.update(79) == 0);
    assert(animation.frame_index() == 0);
    assert(animation.update(1) == 7);
    assert(animation.frame_index() == 1);
    assert(animation.update(220) == 8);
    assert(animation.frame_index() == 0);
    assert(!animation.finished());

    SpriteSurface surface(8, 6);
    surface.clear({0, 0, 255, 255});
    SpriteRenderer renderer(surface);
    renderer.begin_frame();

    Sprite background;
    background.texture = &indexed;
    background.palette = &palette;
    background.x = 1.0F;
    background.y = 1.0F;
    background.layer = 0;
    assert(renderer.submit(background));

    const std::array<Color, 1> white_pixel{{{255, 255, 255, 128}}};
    const SpriteTexture white = SpriteTexture::rgba(1, 1, white_pixel);
    Sprite translucent;
    translucent.texture = &white;
    translucent.x = 2.0F;
    translucent.y = 1.0F;
    translucent.layer = 1;
    assert(renderer.submit(translucent));

    Sprite clipped = background;
    clipped.x = -1.0F;
    clipped.y = 4.0F;
    clipped.flip_x = true;
    clipped.scale_x = 2.0F;
    clipped.layer = 2;
    assert(renderer.submit(clipped));

    Sprite invalid = background;
    invalid.scale_x = 0.0F;
    assert(!renderer.submit(invalid));

    assert(renderer.flush());
    assert((surface.pixel(1, 1) == Color{0, 0, 255, 255}));
    assert(surface.pixel(2, 1).r == 255);
    assert(surface.pixel(2, 1).g == 128);
    assert(surface.pixel(2, 1).b == 128);
    assert(surface.pixel(1, 2) == palette.colors[1]);

    const SpriteTelemetry& telemetry = renderer.telemetry();
    assert(telemetry.submitted == 4);
    assert(telemetry.visible == 3);
    assert(telemetry.draw_calls == 3);
    assert(telemetry.pixels_tested > 0);
    assert(telemetry.pixels_written > 0);
    assert(telemetry.transparent_skips > 0);
    assert(telemetry.clipped_pixels > 0);
    assert(telemetry.palette_lookups > 0);

    SpriteSurface effects(1, 1);
    effects.clear({40, 80, 120, 255});
    const std::array<Color, 1> effect_pixel{{{80, 40, 20, 128}}};
    const SpriteTexture effect_texture = SpriteTexture::rgba(1, 1, effect_pixel);
    for (BlendMode mode : {BlendMode::Additive, BlendMode::Multiply,
                           BlendMode::Screen, BlendMode::PremultipliedAlpha,
                           BlendMode::Opaque, BlendMode::ColorKey}) {
        SpriteRenderer effect_renderer(effects);
        effect_renderer.begin_frame();
        Sprite effect;
        effect.texture = &effect_texture;
        effect.blend = mode;
        assert(effect_renderer.submit(effect));
        assert(effect_renderer.flush());
        assert(effects.pixel(0, 0).a > 0);
    }

    std::cout << "frame,sprites,draw_calls,pixels_written,transparent_skips,clipped_pixels,palette_lookups\n";
    std::cout << "0," << telemetry.visible << ',' << telemetry.draw_calls << ','
              << telemetry.pixels_written << ',' << telemetry.transparent_skips << ','
              << telemetry.clipped_pixels << ',' << telemetry.palette_lookups << '\n';
    std::cout << "SPRITE_SCENE_PASS\n";
}
