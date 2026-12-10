#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace engine::sprites {

struct Color {
    std::uint8_t r = 0, g = 0, b = 0, a = 255;
    friend bool operator==(const Color&, const Color&) = default;
};

enum class PixelFormat : std::uint8_t { RGBA8, Indexed4 };

struct SpriteBakeSettings {
    std::uint32_t output_width = 0;
    std::uint32_t output_height = 0;
    std::uint8_t alpha_threshold = 16;
    float saturation = 1.2F;
    float contrast = 1.08F;
    float sharpen = 0.2F;
    bool ordered_dither = true;
};
enum class BlendMode : std::uint8_t {
    Opaque, Alpha, PremultipliedAlpha, Additive, Multiply, Screen, ColorKey
};

struct RectU {
    std::uint32_t x = 0, y = 0, width = 0, height = 0;
};

struct Palette {
    std::array<Color, 16> colors{};
    [[nodiscard]] Color lookup(std::uint8_t index) const noexcept;
};

class PaletteCycle {
public:
    [[nodiscard]] bool configure(std::uint8_t first, std::uint8_t last,
                                 std::uint32_t interval_ms) noexcept;
    void reset() noexcept { elapsed_ms_ = 0; }
    [[nodiscard]] std::uint64_t advance(Palette& palette, std::uint32_t delta_ms) noexcept;
private:
    std::uint8_t first_ = 1, last_ = 1;
    std::uint32_t interval_ms_ = 0;
    std::uint64_t elapsed_ms_ = 0;
};

class SpriteTexture {
public:
    SpriteTexture() = default;
    [[nodiscard]] static SpriteTexture rgba(std::uint32_t width, std::uint32_t height,
                                             std::span<const Color> pixels);
    // Two 4-bit palette indices per byte; the low nibble is the first pixel.
    [[nodiscard]] static SpriteTexture indexed4(std::uint32_t width, std::uint32_t height,
                                                  std::span<const std::uint8_t> packed_pixels);
    [[nodiscard]] static SpriteTexture bake_indexed4(
        std::uint32_t source_width, std::uint32_t source_height,
        std::span<const Color> source_pixels, const Palette& palette,
        const SpriteBakeSettings& settings = {});
    [[nodiscard]] bool valid() const noexcept;
    [[nodiscard]] std::uint32_t width() const noexcept { return width_; }
    [[nodiscard]] std::uint32_t height() const noexcept { return height_; }
    [[nodiscard]] PixelFormat format() const noexcept { return format_; }
    [[nodiscard]] std::size_t byte_size() const noexcept { return data_.size(); }
    [[nodiscard]] Color sample(std::uint32_t x, std::uint32_t y,
                               const Palette* palette = nullptr) const noexcept;
private:
    std::uint32_t width_ = 0, height_ = 0;
    PixelFormat format_ = PixelFormat::RGBA8;
    std::vector<std::uint8_t> data_;
};

struct AtlasRegion {
    std::string name;
    RectU source;
};

class SpriteAtlas {
public:
    [[nodiscard]] bool add(AtlasRegion region);
    [[nodiscard]] const AtlasRegion* find(std::string_view name) const noexcept;
    [[nodiscard]] std::span<const AtlasRegion> regions() const noexcept { return regions_; }
private:
    std::vector<AtlasRegion> regions_;
};

struct Sprite {
    const SpriteTexture* texture = nullptr;
    RectU source{};
    float x = 0.0F, y = 0.0F;
    float scale_x = 1.0F, scale_y = 1.0F;
    Color tint{255, 255, 255, 255};
    float opacity = 1.0F;
    std::int32_t layer = 0;
    std::int32_t order = 0;
    BlendMode blend = BlendMode::Alpha;
    const Palette* palette = nullptr;
    bool flip_x = false, flip_y = false;
    bool visible = true;
};

struct AnimationFrame {
    RectU source;
    std::uint32_t duration_ms = 100;
    std::uint32_t event_id = 0;
};

class SpriteAnimation {
public:
    [[nodiscard]] bool set_frames(std::vector<AnimationFrame> frames, bool loop = true);
    void reset() noexcept;
    [[nodiscard]] std::uint32_t update(std::uint32_t delta_ms) noexcept;
    [[nodiscard]] RectU current_frame() const noexcept;
    [[nodiscard]] std::size_t frame_index() const noexcept { return frame_index_; }
    [[nodiscard]] bool finished() const noexcept { return finished_; }
private:
    std::vector<AnimationFrame> frames_;
    std::size_t frame_index_ = 0;
    std::uint32_t elapsed_ms_ = 0;
    bool loop_ = true;
    bool finished_ = true;
};

class SpriteSurface {
public:
    SpriteSurface() = default;
    SpriteSurface(std::uint32_t width, std::uint32_t height);
    [[nodiscard]] bool resize(std::uint32_t width, std::uint32_t height);
    void clear(Color color) noexcept;
    [[nodiscard]] std::uint32_t width() const noexcept { return width_; }
    [[nodiscard]] std::uint32_t height() const noexcept { return height_; }
    [[nodiscard]] std::span<const Color> pixels() const noexcept { return pixels_; }
    [[nodiscard]] Color pixel(std::uint32_t x, std::uint32_t y) const noexcept;
private:
    friend class SpriteRenderer;
    std::uint32_t width_ = 0, height_ = 0;
    std::vector<Color> pixels_;
};

struct SpriteTelemetry {
    std::uint64_t submitted = 0;
    std::uint64_t visible = 0;
    std::uint64_t draw_calls = 0;
    std::uint64_t pixels_tested = 0;
    std::uint64_t pixels_written = 0;
    std::uint64_t transparent_skips = 0;
    std::uint64_t clipped_pixels = 0;
    std::uint64_t palette_lookups = 0;
};

class SpriteRenderer {
public:
    explicit SpriteRenderer(SpriteSurface& target) noexcept : target_(target) {}
    void begin_frame() noexcept;
    [[nodiscard]] bool submit(const Sprite& sprite);
    [[nodiscard]] bool flush();
    [[nodiscard]] const SpriteTelemetry& telemetry() const noexcept { return telemetry_; }
private:
    struct QueuedSprite { Sprite sprite; std::uint64_t sequence = 0; };
    [[nodiscard]] bool draw_one(const Sprite& sprite) noexcept;
    SpriteSurface& target_;
    std::vector<QueuedSprite> queue_;
    SpriteTelemetry telemetry_{};
    std::uint64_t next_sequence_ = 0;
};

} // namespace engine::sprites
