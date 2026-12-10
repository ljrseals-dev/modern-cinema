#pragma once

#include "engine/core/math.hpp"
#include "engine/rhi/rhi.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace engine::renderer {
struct Camera {
    engine::core::Vec3 position{0.0F, 0.0F, 3.0F};
    engine::core::Vec3 target{0.0F, 0.0F, 0.0F};
    engine::core::Vec3 up{0.0F, 1.0F, 0.0F};
    float vertical_fov = engine::core::to_radians(60.0F);
    float near_plane = 0.1F;
    float far_plane = 1000.0F;
    [[nodiscard]] engine::core::Mat4 view() const noexcept;
    [[nodiscard]] engine::core::Mat4 projection(float aspect) const noexcept;
};

struct PbrMaterial {
    engine::core::Vec4 base_color{1.0F, 1.0F, 1.0F, 1.0F};
    float metallic = 0.0F;
    float roughness = 1.0F;
};

struct RenderPass {
    std::string name;
    std::vector<std::string> reads;
    std::vector<std::string> writes;
    std::vector<std::string> after;
    std::function<void()> execute;
};

class RenderGraph {
public:
    [[nodiscard]] bool add_pass(RenderPass pass);
    [[nodiscard]] bool compile(std::string* error = nullptr);
    [[nodiscard]] bool execute(std::string* error = nullptr) const;
    [[nodiscard]] std::size_t pass_count() const noexcept { return passes_.size(); }
    [[nodiscard]] const std::vector<std::size_t>& execution_order() const noexcept { return order_; }
private:
    std::vector<RenderPass> passes_;
    std::vector<std::size_t> order_;
};

class Renderer {
public:
    explicit Renderer(engine::rhi::Device& device) : device_(device) {}
    [[nodiscard]] bool begin_frame() noexcept;
    [[nodiscard]] bool draw(std::uint32_t vertex_count, std::uint32_t instances = 1) noexcept;
    [[nodiscard]] bool end_frame() noexcept;
    [[nodiscard]] const Camera& camera() const noexcept { return camera_; }
    Camera& camera() noexcept { return camera_; }
    [[nodiscard]] std::uint64_t frame_count() const noexcept { return frame_count_; }
private:
    engine::rhi::Device& device_;
    engine::rhi::CommandBuffer commands_;
    Camera camera_;
    std::uint64_t frame_count_ = 0;
    bool recording_ = false;
};
} // namespace engine::renderer
