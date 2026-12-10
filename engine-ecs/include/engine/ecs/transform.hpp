#pragma once

// ============================================================================
// Local / World transform components + hierarchy propagation
// Flat array, topological order for batch matrix multiplication
// ============================================================================

#include "engine/core/math.hpp"
#include "entity.hpp"
#include "registry.hpp"

#include <vector>
#include <cstdint>

namespace engine::ecs {

struct LocalTransform {
    engine::core::Vec3 position{0.f, 0.f, 0.f};
    engine::core::Quat rotation{};
    engine::core::Vec3 scale{1.f, 1.f, 1.f};

    [[nodiscard]] engine::core::Mat4 to_matrix() const noexcept {
        auto t = engine::core::Mat4::translation(position);
        auto r = rotation.to_mat4();
        auto s = engine::core::Mat4::scale(scale);
        return t * r * s;
    }
};

struct WorldTransform {
    engine::core::Mat4 matrix = engine::core::Mat4::identity();
};

struct Hierarchy {
    Entity parent{};
    Entity first_child{};
    Entity next_sibling{};
    Entity prev_sibling{};
    std::uint32_t depth = 0;
};

// Propagate LocalTransform → WorldTransform in topological order
inline void propagate_transforms(Registry& reg) {
    // First pass: collect roots and ensure WorldTransform exists
    std::vector<Entity> roots;
    reg.each<LocalTransform>([&](Entity e, LocalTransform&) {
        if (!reg.has<WorldTransform>(e)) {
            reg.emplace<WorldTransform>(e);
        }
        if (!reg.has<Hierarchy>(e) || !reg.get<Hierarchy>(e).parent.valid()) {
            roots.push_back(e);
        }
    });

    // Simple recursive propagation (can be replaced by explicit topological sort later)
    std::function<void(Entity, const engine::core::Mat4&)> recurse =
        [&](Entity e, const engine::core::Mat4& parent_world) {
            auto& local = reg.get<LocalTransform>(e);
            auto& world = reg.get<WorldTransform>(e);
            world.matrix = parent_world * local.to_matrix();

            if (reg.has<Hierarchy>(e)) {
                Entity child = reg.get<Hierarchy>(e).first_child;
                while (child.valid()) {
                    recurse(child, world.matrix);
                    child = reg.has<Hierarchy>(child) ? reg.get<Hierarchy>(child).next_sibling : Entity{};
                }
            }
        };

    for (Entity root : roots) {
        recurse(root, engine::core::Mat4::identity());
    }
}

} // namespace engine::ecs
