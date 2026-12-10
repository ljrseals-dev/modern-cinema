#pragma once

#include <cstdint>

namespace engine::ecs {

// Generational entity ID – low 32 bits = index, high 32 bits = generation
struct Entity {
    std::uint64_t id = 0;

    constexpr Entity() = default;
    constexpr explicit Entity(std::uint64_t id_) : id(id_) {}

    [[nodiscard]] constexpr std::uint32_t index() const noexcept {
        return static_cast<std::uint32_t>(id & 0xFFFFFFFFu);
    }
    [[nodiscard]] constexpr std::uint32_t generation() const noexcept {
        return static_cast<std::uint32_t>(id >> 32);
    }

    [[nodiscard]] constexpr bool valid() const noexcept { return id != 0; }

    constexpr bool operator==(const Entity& o) const noexcept { return id == o.id; }
    constexpr bool operator!=(const Entity& o) const noexcept { return id != o.id; }
};

inline constexpr Entity make_entity(std::uint32_t index, std::uint32_t generation) noexcept {
    return Entity{(static_cast<std::uint64_t>(generation) << 32) | index};
}

} // namespace engine::ecs
