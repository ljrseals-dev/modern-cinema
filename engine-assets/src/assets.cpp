#include "engine/assets/assets.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <fstream>
#include <limits>
#include <type_traits>
#include <utility>

namespace engine::assets {
namespace {
constexpr std::array<char, 8> kMagic{'E', 'N', 'G', 'M', 'E', 'S', 'H', '1'};
constexpr std::size_t kHeaderSize = 28;
static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559,
              "Engine mesh format requires IEEE-754 32-bit floats");

void append_u32(std::vector<std::byte>& output, std::uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8) {
        output.push_back(static_cast<std::byte>((value >> shift) & 0xffU));
    }
}

void append_u64(std::vector<std::byte>& output, std::uint64_t value) {
    for (unsigned shift = 0; shift < 64; shift += 8) {
        output.push_back(static_cast<std::byte>((value >> shift) & 0xffU));
    }
}

void append_float(std::vector<std::byte>& output, float value) {
    append_u32(output, std::bit_cast<std::uint32_t>(value));
}

bool read_u32(std::span<const std::byte> bytes, std::size_t& offset,
              std::uint32_t& value) noexcept {
    if (offset > bytes.size() || bytes.size() - offset < 4) return false;
    value = 0;
    for (unsigned i = 0; i < 4; ++i) {
        value |= static_cast<std::uint32_t>(
            std::to_integer<std::uint8_t>(bytes[offset++])) << (i * 8U);
    }
    return true;
}

bool read_u64(std::span<const std::byte> bytes, std::size_t& offset,
              std::uint64_t& value) noexcept {
    if (offset > bytes.size() || bytes.size() - offset < 8) return false;
    value = 0;
    for (unsigned i = 0; i < 8; ++i) {
        value |= static_cast<std::uint64_t>(
            std::to_integer<std::uint8_t>(bytes[offset++])) << (i * 8U);
    }
    return true;
}

bool read_float(std::span<const std::byte> bytes, std::size_t& offset,
                float& value) noexcept {
    std::uint32_t bits = 0;
    if (!read_u32(bytes, offset, bits)) return false;
    value = std::bit_cast<float>(bits);
    return true;
}
} // namespace

std::uint64_t AssetCompiler::checksum(std::span<const std::byte> bytes) noexcept {
    std::uint64_t hash = 1469598103934665603ULL;
    for (const auto byte : bytes) {
        hash ^= std::to_integer<std::uint8_t>(byte);
        hash *= 1099511628211ULL;
    }
    return hash;
}

bool AssetCompiler::validate(const MeshAsset& mesh, std::string* error) noexcept {
    const auto fail = [error](const char* message) {
        if (error != nullptr) *error = message;
        return false;
    };
    if (mesh.vertices.empty()) return fail("mesh has no vertices");
    if (mesh.indices.size() % 3 != 0) return fail("index count is not a triangle list");
    for (const auto index : mesh.indices) {
        if (index >= mesh.vertices.size()) return fail("mesh index is out of range");
    }
    for (const auto& vertex : mesh.vertices) {
        if (!std::isfinite(vertex.position.x) || !std::isfinite(vertex.position.y) ||
            !std::isfinite(vertex.position.z) || !std::isfinite(vertex.normal.x) ||
            !std::isfinite(vertex.normal.y) || !std::isfinite(vertex.normal.z) ||
            !std::isfinite(vertex.uv.x) || !std::isfinite(vertex.uv.y)) {
            return fail("mesh contains non-finite vertex data");
        }
    }
    return true;
}

bool AssetCompiler::write_mesh(const std::filesystem::path& path,
                               const MeshAsset& mesh, std::string* error) {
    if (!validate(mesh, error)) return false;
    if (mesh.vertices.size() > std::numeric_limits<std::uint32_t>::max() ||
        mesh.indices.size() > std::numeric_limits<std::uint32_t>::max()) {
        if (error != nullptr) *error = "mesh exceeds file format limits";
        return false;
    }

    std::vector<std::byte> payload;
    if (mesh.vertices.size() > (payload.max_size() / 32U) ||
        mesh.indices.size() > (payload.max_size() / 4U)) {
        if (error != nullptr) *error = "mesh payload exceeds addressable size";
        return false;
    }
    const auto vertex_bytes = mesh.vertices.size() * 32U;
    const auto index_bytes = mesh.indices.size() * 4U;
    if (vertex_bytes > payload.max_size() - index_bytes) {
        if (error != nullptr) *error = "mesh payload size overflow";
        return false;
    }
    payload.reserve(vertex_bytes + index_bytes);

    for (const auto& vertex : mesh.vertices) {
        append_float(payload, vertex.position.x);
        append_float(payload, vertex.position.y);
        append_float(payload, vertex.position.z);
        append_float(payload, vertex.normal.x);
        append_float(payload, vertex.normal.y);
        append_float(payload, vertex.normal.z);
        append_float(payload, vertex.uv.x);
        append_float(payload, vertex.uv.y);
    }
    for (const auto index : mesh.indices) append_u32(payload, index);

    std::vector<std::byte> header;
    header.reserve(kHeaderSize);
    for (const char character : kMagic) header.push_back(static_cast<std::byte>(character));
    append_u32(header, kAssetVersion);
    append_u32(header, static_cast<std::uint32_t>(mesh.vertices.size()));
    append_u32(header, static_cast<std::uint32_t>(mesh.indices.size()));
    append_u64(header, checksum(payload));

    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        if (error != nullptr) *error = "cannot open output file";
        return false;
    }
    output.write(reinterpret_cast<const char*>(header.data()),
                 static_cast<std::streamsize>(header.size()));
    output.write(reinterpret_cast<const char*>(payload.data()),
                 static_cast<std::streamsize>(payload.size()));
    if (!output) {
        if (error != nullptr) *error = "failed writing mesh asset";
        return false;
    }
    return true;
}

bool AssetCompiler::read_mesh(const std::filesystem::path& path,
                              MeshAsset& mesh, std::string* error) {
    const auto fail = [error](const char* message) {
        if (error != nullptr) *error = message;
        return false;
    };

    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) return fail("cannot open mesh asset");
    const auto length = input.tellg();
    if (length < static_cast<std::streamoff>(kHeaderSize)) {
        return fail("mesh asset is truncated");
    }
    const auto unsigned_length = static_cast<std::uintmax_t>(length);
    if (unsigned_length > std::numeric_limits<std::size_t>::max()) {
        return fail("mesh asset is too large");
    }

    std::vector<std::byte> bytes(static_cast<std::size_t>(unsigned_length));
    input.seekg(0);
    input.read(reinterpret_cast<char*>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
    if (!input) return fail("failed reading mesh asset");

    for (std::size_t i = 0; i < kMagic.size(); ++i) {
        if (bytes[i] != static_cast<std::byte>(kMagic[i])) return fail("invalid mesh magic");
    }

    const std::span<const std::byte> view(bytes);
    std::size_t offset = kMagic.size();
    std::uint32_t version = 0;
    std::uint32_t vertex_count = 0;
    std::uint32_t index_count = 0;
    std::uint64_t expected_checksum = 0;
    if (!read_u32(view, offset, version) || !read_u32(view, offset, vertex_count) ||
        !read_u32(view, offset, index_count) || !read_u64(view, offset, expected_checksum) ||
        version != kAssetVersion) {
        return fail("invalid mesh header or unsupported version");
    }

    const auto payload_size =
        static_cast<std::uint64_t>(vertex_count) * 32ULL +
        static_cast<std::uint64_t>(index_count) * 4ULL;
    if (payload_size != static_cast<std::uint64_t>(bytes.size() - kHeaderSize)) {
        return fail("mesh payload size mismatch");
    }
    const auto payload = view.subspan(kHeaderSize);
    if (checksum(payload) != expected_checksum) return fail("mesh payload checksum mismatch");

    MeshAsset candidate;
    candidate.vertices.resize(vertex_count);
    candidate.indices.resize(index_count);
    offset = kHeaderSize;
    for (auto& vertex : candidate.vertices) {
        if (!read_float(view, offset, vertex.position.x) ||
            !read_float(view, offset, vertex.position.y) ||
            !read_float(view, offset, vertex.position.z) ||
            !read_float(view, offset, vertex.normal.x) ||
            !read_float(view, offset, vertex.normal.y) ||
            !read_float(view, offset, vertex.normal.z) ||
            !read_float(view, offset, vertex.uv.x) ||
            !read_float(view, offset, vertex.uv.y)) {
            return fail("truncated vertex payload");
        }
    }
    for (auto& index : candidate.indices) {
        if (!read_u32(view, offset, index)) return fail("truncated index payload");
    }
    if (!validate(candidate, error)) return false;
    mesh = std::move(candidate);
    return true;
}
} // namespace engine::assets
