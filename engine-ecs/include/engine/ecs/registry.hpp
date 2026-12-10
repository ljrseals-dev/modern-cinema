#pragma once

// ============================================================================
// Sparse-set based ECS registry
// O(1) entity create/destroy, dense component arrays, generational IDs
// ============================================================================

#include "entity.hpp"
#include "engine/core/allocator.hpp"

#include <vector>
#include <unordered_map>
#include <typeindex>
#include <memory>
#include <cassert>
#include <algorithm>
#include <functional>

namespace engine::ecs {

// ---------------------------------------------------------------------------
// Component storage (sparse-set)
// ---------------------------------------------------------------------------
template <typename T>
class ComponentPool {
public:
    void ensure_size(std::uint32_t entity_index) {
        if (sparse_.size() <= entity_index) {
            sparse_.resize(entity_index + 1, static_cast<std::uint32_t>(-1));
        }
    }

    [[nodiscard]] bool has(std::uint32_t entity_index) const noexcept {
        return entity_index < sparse_.size() &&
               sparse_[entity_index] != static_cast<std::uint32_t>(-1) &&
               sparse_[entity_index] < dense_.size() &&
               dense_[sparse_[entity_index]] == entity_index;
    }

    T& get(std::uint32_t entity_index) {
        assert(has(entity_index));
        return components_[sparse_[entity_index]];
    }

    const T& get(std::uint32_t entity_index) const {
        assert(has(entity_index));
        return components_[sparse_[entity_index]];
    }

    template <typename... Args>
    T& emplace(std::uint32_t entity_index, Args&&... args) {
        ensure_size(entity_index);
        if (has(entity_index)) {
            components_[sparse_[entity_index]] = T(std::forward<Args>(args)...);
            return components_[sparse_[entity_index]];
        }
        sparse_[entity_index] = static_cast<std::uint32_t>(dense_.size());
        dense_.push_back(entity_index);
        components_.emplace_back(std::forward<Args>(args)...);
        return components_.back();
    }

    void remove(std::uint32_t entity_index) {
        if (!has(entity_index)) return;
        std::uint32_t dense_idx = sparse_[entity_index];
        std::uint32_t last_entity = dense_.back();

        dense_[dense_idx] = last_entity;
        components_[dense_idx] = std::move(components_.back());
        sparse_[last_entity] = dense_idx;

        dense_.pop_back();
        components_.pop_back();
        sparse_[entity_index] = static_cast<std::uint32_t>(-1);
    }

    [[nodiscard]] std::size_t size() const noexcept { return dense_.size(); }
    [[nodiscard]] const std::vector<std::uint32_t>& dense() const noexcept { return dense_; }
    [[nodiscard]] std::vector<T>& components() noexcept { return components_; }
    [[nodiscard]] const std::vector<T>& components() const noexcept { return components_; }

private:
    std::vector<std::uint32_t> sparse_;
    std::vector<std::uint32_t> dense_;
    std::vector<T>             components_;
};

// ---------------------------------------------------------------------------
// Type-erased pool interface
// ---------------------------------------------------------------------------
struct IComponentPool {
    virtual ~IComponentPool() = default;
    virtual void remove(std::uint32_t entity_index) = 0;
};

template <typename T>
struct TypedPool final : IComponentPool {
    ComponentPool<T> pool;
    void remove(std::uint32_t entity_index) override { pool.remove(entity_index); }
};

// ---------------------------------------------------------------------------
// Registry
// ---------------------------------------------------------------------------
class Registry {
public:
    Entity create() {
        std::uint32_t index;
        if (!free_list_.empty()) {
            index = free_list_.back();
            free_list_.pop_back();
            generations_[index] += 1;
        } else {
            index = static_cast<std::uint32_t>(generations_.size());
            generations_.push_back(1);
        }
        return make_entity(index, generations_[index]);
    }

    void destroy(Entity e) {
        if (!valid(e)) return;
        std::uint32_t idx = e.index();
        // Remove from all component pools
        for (auto& [tid, pool] : pools_) {
            pool->remove(idx);
        }
        free_list_.push_back(idx);
        // Bump generation so stale handles become invalid
        generations_[idx] += 1;
    }

    [[nodiscard]] bool valid(Entity e) const noexcept {
        std::uint32_t idx = e.index();
        return idx < generations_.size() && generations_[idx] == e.generation();
    }

    template <typename T, typename... Args>
    T& emplace(Entity e, Args&&... args) {
        assert(valid(e));
        auto& pool = get_or_create_pool<T>();
        return pool.emplace(e.index(), std::forward<Args>(args)...);
    }

    template <typename T>
    [[nodiscard]] bool has(Entity e) const {
        if (!valid(e)) return false;
        auto it = pools_.find(std::type_index(typeid(T)));
        if (it == pools_.end()) return false;
        auto* typed = static_cast<TypedPool<T>*>(it->second.get());
        return typed->pool.has(e.index());
    }

    template <typename T>
    T& get(Entity e) {
        assert(has<T>(e));
        auto* typed = static_cast<TypedPool<T>*>(pools_.at(std::type_index(typeid(T))).get());
        return typed->pool.get(e.index());
    }

    template <typename T>
    const T& get(Entity e) const {
        assert(has<T>(e));
        auto* typed = static_cast<const TypedPool<T>*>(pools_.at(std::type_index(typeid(T))).get());
        return typed->pool.get(e.index());
    }

    template <typename T>
    void remove(Entity e) {
        if (!valid(e)) return;
        auto it = pools_.find(std::type_index(typeid(T)));
        if (it != pools_.end()) {
            it->second->remove(e.index());
        }
    }

    // Simple view for a single component type
    template <typename T>
    void each(std::function<void(Entity, T&)> fn) {
        auto it = pools_.find(std::type_index(typeid(T)));
        if (it == pools_.end()) return;
        auto* typed = static_cast<TypedPool<T>*>(it->second.get());
        auto& dense = typed->pool.dense();
        auto& comps = typed->pool.components();
        for (std::size_t i = 0; i < dense.size(); ++i) {
            std::uint32_t idx = dense[i];
            Entity e = make_entity(idx, generations_[idx]);
            if (valid(e)) {
                fn(e, comps[i]);
            }
        }
    }

    [[nodiscard]] std::size_t alive_count() const noexcept {
        return generations_.size() - free_list_.size();
    }

private:
    template <typename T>
    ComponentPool<T>& get_or_create_pool() {
        auto tid = std::type_index(typeid(T));
        auto it = pools_.find(tid);
        if (it == pools_.end()) {
            auto pool = std::make_unique<TypedPool<T>>();
            auto* raw = pool.get();
            pools_.emplace(tid, std::move(pool));
            return raw->pool;
        }
        return static_cast<TypedPool<T>*>(it->second.get())->pool;
    }

    std::vector<std::uint32_t> generations_;
    std::vector<std::uint32_t> free_list_;
    std::unordered_map<std::type_index, std::unique_ptr<IComponentPool>> pools_;
};

} // namespace engine::ecs
