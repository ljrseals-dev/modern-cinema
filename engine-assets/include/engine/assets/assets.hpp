#pragma once

#include "engine/core/math.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace engine::assets {
inline constexpr std::uint32_t kAssetVersion = 1;

struct MeshVertex {
    engine::core::Vec3 position{};
    engine::core::Vec3 normal{0.0F, 1.0F, 0.0F};
    engine::core::Vec2 uv{};
};

struct MeshAsset {
    std::vector<MeshVertex> vertices;
    std::vector<std::uint32_t> indices;
};

struct AssetMetadata {
    std::uint32_t version = kAssetVersion;
    std::uint64_t payload_size = 0;
    std::uint64_t checksum = 0;
};

class AssetCompiler {
public:
    [[nodiscard]] static bool validate(const MeshAsset& mesh, std::string* error = nullptr) noexcept;
    [[nodiscard]] static bool write_mesh(const std::filesystem::path& path,
                                         const MeshAsset& mesh,
                                         std::string* error = nullptr);
    [[nodiscard]] static bool read_mesh(const std::filesystem::path& path,
                                        MeshAsset& mesh,
                                        std::string* error = nullptr);
    [[nodiscard]] static std::uint64_t checksum(std::span<const std::byte> bytes) noexcept;
};
} // namespace engine::assets
