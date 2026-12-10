#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace engine::rhi {

enum class Backend : std::uint8_t { Vulkan, D3D12, Metal, WebGPU, Null };
enum class Result : std::uint8_t { Success, Unsupported, InvalidArgument, OutOfMemory, InvalidState };
enum class BufferUsage : std::uint8_t { Vertex, Index, Uniform, Storage, Staging };
enum class TextureFormat : std::uint8_t { RGBA8_UNorm, RGBA16_Float, D32_Float };

struct DeviceDesc { Backend backend = Backend::Null; bool enable_validation = false; };
struct BufferDesc { std::size_t size = 0; BufferUsage usage = BufferUsage::Vertex; bool host_visible = true; };
struct TextureDesc { std::uint32_t width = 1, height = 1; TextureFormat format = TextureFormat::RGBA8_UNorm; };
struct Extent2D { std::uint32_t width = 1, height = 1; };
struct DrawCommand { std::uint32_t vertex_count = 0, instance_count = 1, first_vertex = 0, first_instance = 0; };

class Buffer {
public:
    explicit Buffer(BufferDesc desc);
    [[nodiscard]] const BufferDesc& desc() const noexcept { return desc_; }
    [[nodiscard]] std::span<std::byte> bytes() noexcept { return storage_; }
    [[nodiscard]] std::span<const std::byte> bytes() const noexcept { return storage_; }
    [[nodiscard]] bool write(std::size_t offset, std::span<const std::byte> data) noexcept;
private:
    BufferDesc desc_;
    std::vector<std::byte> storage_;
};

class Texture {
public:
    explicit Texture(TextureDesc desc);
    [[nodiscard]] const TextureDesc& desc() const noexcept { return desc_; }
    [[nodiscard]] std::span<std::byte> bytes() noexcept { return storage_; }
private:
    TextureDesc desc_;
    std::vector<std::byte> storage_;
};

class CommandBuffer {
public:
    enum class State : std::uint8_t { Initial, Recording, Executable };
    [[nodiscard]] Result begin() noexcept;
    [[nodiscard]] Result draw(DrawCommand command) noexcept;
    [[nodiscard]] Result end() noexcept;
    void reset() noexcept;
    [[nodiscard]] State state() const noexcept { return state_; }
    [[nodiscard]] std::span<const DrawCommand> draws() const noexcept { return draws_; }
private:
    State state_ = State::Initial;
    std::vector<DrawCommand> draws_;
};

class Swapchain {
public:
    explicit Swapchain(Extent2D extent) : extent_(extent) {}
    [[nodiscard]] Extent2D extent() const noexcept { return extent_; }
    [[nodiscard]] Result resize(Extent2D extent) noexcept;
    [[nodiscard]] std::uint64_t present_count() const noexcept { return present_count_; }
    void present() noexcept { ++present_count_; }
private:
    Extent2D extent_;
    std::uint64_t present_count_ = 0;
};

class Device {
public:
    explicit Device(DeviceDesc desc) : desc_(desc) {}
    [[nodiscard]] static Result create(const DeviceDesc& desc, std::unique_ptr<Device>& out) noexcept;
    [[nodiscard]] Backend backend() const noexcept { return desc_.backend; }
    [[nodiscard]] Result create_buffer(const BufferDesc& desc, std::unique_ptr<Buffer>& out) const noexcept;
    [[nodiscard]] Result create_texture(const TextureDesc& desc, std::unique_ptr<Texture>& out) const noexcept;
    [[nodiscard]] Result create_swapchain(Extent2D extent, std::unique_ptr<Swapchain>& out) const noexcept;
    [[nodiscard]] Result submit(const CommandBuffer& command_buffer) noexcept;
    [[nodiscard]] std::uint64_t submitted_frames() const noexcept { return submitted_frames_; }
private:
    DeviceDesc desc_;
    std::uint64_t submitted_frames_ = 0;
};

[[nodiscard]] const char* result_name(Result result) noexcept;
[[nodiscard]] bool backend_available(Backend backend) noexcept;

} // namespace engine::rhi
