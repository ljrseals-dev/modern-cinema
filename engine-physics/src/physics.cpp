#include "engine/physics/physics.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace engine::physics {
bool Aabb::valid() const noexcept {
    return min.x <= max.x && min.y <= max.y && min.z <= max.z;
}

bool Aabb::overlaps(const Aabb& other) const noexcept {
    return min.x <= other.max.x && max.x >= other.min.x &&
           min.y <= other.max.y && max.y >= other.min.y &&
           min.z <= other.max.z && max.z >= other.min.z;
}

bool Aabb::intersects_ray(const engine::core::Vec3& origin,
                          const engine::core::Vec3& direction,
                          float max_distance) const noexcept {
    if (!valid() || !std::isfinite(max_distance) || max_distance < 0.0F) return false;
    float near_distance = 0.0F;
    float far_distance = max_distance;
    const float origins[3] = {origin.x, origin.y, origin.z};
    const float directions[3] = {direction.x, direction.y, direction.z};
    const float minimums[3] = {min.x, min.y, min.z};
    const float maximums[3] = {max.x, max.y, max.z};

    for (int axis = 0; axis < 3; ++axis) {
        if (std::fabs(directions[axis]) < 1.0e-8F) {
            if (origins[axis] < minimums[axis] || origins[axis] > maximums[axis]) return false;
            continue;
        }
        float first = (minimums[axis] - origins[axis]) / directions[axis];
        float second = (maximums[axis] - origins[axis]) / directions[axis];
        if (first > second) std::swap(first, second);
        near_distance = std::max(near_distance, first);
        far_distance = std::min(far_distance, second);
        if (near_distance > far_distance) return false;
    }
    return true;
}

void SpatialIndex::rebuild(std::span<const SpatialItem> items) {
    items_.clear();
    nodes_.clear();
    items_.reserve(items.size());
    for (const auto& item : items) {
        if (item.bounds.valid()) items_.push_back(item);
    }
    if (items_.empty()) return;
    if (items_.size() > static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max())) {
        items_.clear();
        return;
    }
    nodes_.reserve(items_.size() * 2);
    (void)build_node(0, static_cast<std::uint32_t>(items_.size()));
}

std::uint32_t SpatialIndex::build_node(std::uint32_t begin, std::uint32_t end) {
    const auto index = static_cast<std::uint32_t>(nodes_.size());
    nodes_.push_back({});

    Aabb bounds = items_[begin].bounds;
    for (auto i = begin + 1; i < end; ++i) {
        const auto& item_bounds = items_[i].bounds;
        bounds.min = {std::min(bounds.min.x, item_bounds.min.x),
                      std::min(bounds.min.y, item_bounds.min.y),
                      std::min(bounds.min.z, item_bounds.min.z)};
        bounds.max = {std::max(bounds.max.x, item_bounds.max.x),
                      std::max(bounds.max.y, item_bounds.max.y),
                      std::max(bounds.max.z, item_bounds.max.z)};
    }
    nodes_[index].bounds = bounds;

    if (end - begin <= 4) {
        nodes_[index].begin = begin;
        nodes_[index].count = end - begin;
        return index;
    }

    const auto extent = bounds.max - bounds.min;
    int axis = extent.y > extent.x ? 1 : 0;
    if ((axis == 0 ? extent.x : extent.y) < extent.z) axis = 2;
    const auto coordinate = [axis](const SpatialItem& item) {
        const auto center = item.bounds.center();
        return axis == 0 ? center.x : (axis == 1 ? center.y : center.z);
    };
    const auto middle = begin + (end - begin) / 2;
    std::nth_element(items_.begin() + begin, items_.begin() + middle, items_.begin() + end,
        [&](const auto& left, const auto& right) {
            return coordinate(left) < coordinate(right);
        });

    const auto left = build_node(begin, middle);
    const auto right = build_node(middle, end);
    nodes_[index].left = left;
    nodes_[index].right = right;
    return index;
}

std::vector<std::uint32_t> SpatialIndex::query(const Aabb& bounds) const {
    std::vector<std::uint32_t> results;
    if (nodes_.empty() || !bounds.valid()) return results;
    std::vector<std::uint32_t> stack{0};
    while (!stack.empty()) {
        const auto node_index = stack.back();
        stack.pop_back();
        const auto& node = nodes_[node_index];
        if (!node.bounds.overlaps(bounds)) continue;
        if (node.leaf()) {
            for (auto i = node.begin; i < node.begin + node.count; ++i) {
                if (items_[i].bounds.overlaps(bounds)) results.push_back(items_[i].id);
            }
        } else {
            stack.push_back(node.left);
            stack.push_back(node.right);
        }
    }
    return results;
}

std::vector<std::uint32_t> SpatialIndex::raycast(
    const engine::core::Vec3& origin,
    const engine::core::Vec3& direction,
    float max_distance) const {
    std::vector<std::uint32_t> results;
    if (nodes_.empty() || !std::isfinite(max_distance) || max_distance < 0.0F) return results;
    std::vector<std::uint32_t> stack{0};
    while (!stack.empty()) {
        const auto node_index = stack.back();
        stack.pop_back();
        const auto& node = nodes_[node_index];
        if (!node.bounds.intersects_ray(origin, direction, max_distance)) continue;
        if (node.leaf()) {
            for (auto i = node.begin; i < node.begin + node.count; ++i) {
                if (items_[i].bounds.intersects_ray(origin, direction, max_distance)) {
                    results.push_back(items_[i].id);
                }
            }
        } else {
            stack.push_back(node.left);
            stack.push_back(node.right);
        }
    }
    return results;
}

void integrate(RigidBody& body, float dt) noexcept {
    if (!std::isfinite(dt) || dt <= 0.0F || !std::isfinite(body.inverse_mass) ||
        body.inverse_mass <= 0.0F) {
        return;
    }
    body.velocity += body.force * (body.inverse_mass * dt);
    body.position += body.velocity * dt;
    body.force = {};
}
} // namespace engine::physics
