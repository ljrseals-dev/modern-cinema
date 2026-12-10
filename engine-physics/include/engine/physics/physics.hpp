#pragma once

#include "engine/core/math.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace engine::physics {
struct Aabb {
    engine::core::Vec3 min{};
    engine::core::Vec3 max{};
    [[nodiscard]] bool valid() const noexcept;
    [[nodiscard]] bool overlaps(const Aabb& other) const noexcept;
    [[nodiscard]] bool intersects_ray(const engine::core::Vec3& origin,
                                      const engine::core::Vec3& direction,
                                      float max_distance) const noexcept;
    [[nodiscard]] engine::core::Vec3 center() const noexcept { return (min + max) * 0.5F; }
};

struct SpatialItem {
    std::uint32_t id = 0;
    Aabb bounds{};
};

class SpatialIndex {
public:
    void rebuild(std::span<const SpatialItem> items);
    [[nodiscard]] std::vector<std::uint32_t> query(const Aabb& bounds) const;
    [[nodiscard]] std::vector<std::uint32_t> raycast(
        const engine::core::Vec3& origin,
        const engine::core::Vec3& direction,
        float max_distance) const;
    [[nodiscard]] std::size_t size() const noexcept { return items_.size(); }
private:
    struct Node {
        Aabb bounds{};
        std::uint32_t left = 0;
        std::uint32_t right = 0;
        std::uint32_t begin = 0;
        std::uint32_t count = 0;
        [[nodiscard]] bool leaf() const noexcept { return count != 0; }
    };
    std::uint32_t build_node(std::uint32_t begin, std::uint32_t end);
    std::vector<SpatialItem> items_;
    std::vector<Node> nodes_;
};

struct RigidBody {
    engine::core::Vec3 position{};
    engine::core::Vec3 velocity{};
    engine::core::Vec3 force{};
    float inverse_mass = 1.0F;
};

void integrate(RigidBody& body, float dt) noexcept;
} // namespace engine::physics
