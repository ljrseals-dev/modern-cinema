#include "engine/rhi/rhi.hpp"

#include <algorithm>
#include <limits>
#include <new>

namespace engine::rhi {
Buffer::Buffer(BufferDesc desc) : desc_(desc), storage_(desc.size) {}

bool Buffer::write(std::size_t offset, std::span<const std::byte> data) noexcept {
    if (offset > storage_.size() || data.size() > storage_.size() - offset) return false;
    std::copy(data.begin(), data.end(), storage_.begin() + static_cast<std::ptrdiff_t>(offset));
    return true;
}

Texture::Texture(TextureDesc desc) : desc_(desc) {
    const std::size_t pixel_size = desc.format == TextureFormat::RGBA16_Float ? 8U : 4U;
    if (desc.width != 0 &&
        static_cast<std::size_t>(desc.height) <=
            std::numeric_limits<std::size_t>::max() / static_cast<std::size_t>(desc.width) / pixel_size) {
        storage_.resize(static_cast<std::size_t>(desc.width) * desc.height * pixel_size);
    }
}

Result CommandBuffer::begin() noexcept {
    if (state_ == State::Recording) return Result::InvalidState;
    draws_.clear();
    state_ = State::Recording;
    return Result::Success;
}

Result CommandBuffer::draw(DrawCommand command) noexcept {
    if (state_ != State::Recording) return Result::InvalidState;
    if (command.vertex_count == 0 || command.instance_count == 0) return Result::InvalidArgument;
    try {
        draws_.push_back(command);
    } catch (...) {
        return Result::OutOfMemory;
    }
    return Result::Success;
}

Result CommandBuffer::end() noexcept {
    if (state_ != State::Recording) return Result::InvalidState;
    state_ = State::Executable;
    return Result::Success;
}

void CommandBuffer::reset() noexcept {
    draws_.clear();
    state_ = State::Initial;
}

Result Swapchain::resize(Extent2D extent) noexcept {
    if (extent.width == 0 || extent.height == 0) return Result::InvalidArgument;
    extent_ = extent;
    return Result::Success;
}

Result Device::create(const DeviceDesc& desc, std::unique_ptr<Device>& out) noexcept {
    out.reset();
    if (!backend_available(desc.backend)) return Result::Unsupported;
    try {
        out = std::make_unique<Device>(desc);
    } catch (...) {
        return Result::OutOfMemory;
    }
    return Result::Success;
}

Result Device::create_buffer(const BufferDesc& desc, std::unique_ptr<Buffer>& out) const noexcept {
    out.reset();
    if (desc.size == 0) return Result::InvalidArgument;
    try {
        out = std::make_unique<Buffer>(desc);
    } catch (...) {
        return Result::OutOfMemory;
    }
    return Result::Success;
}

Result Device::create_texture(const TextureDesc& desc, std::unique_ptr<Texture>& out) const noexcept {
    out.reset();
    if (desc.width == 0 || desc.height == 0) return Result::InvalidArgument;
    try {
        out = std::make_unique<Texture>(desc);
    } catch (...) {
        return Result::OutOfMemory;
    }
    if (out->bytes().empty()) {
        out.reset();
        return Result::OutOfMemory;
    }
    return Result::Success;
}

Result Device::create_swapchain(Extent2D extent, std::unique_ptr<Swapchain>& out) const noexcept {
    out.reset();
    if (extent.width == 0 || extent.height == 0) return Result::InvalidArgument;
    try {
        out = std::make_unique<Swapchain>(extent);
    } catch (...) {
        return Result::OutOfMemory;
    }
    return Result::Success;
}

Result Device::submit(const CommandBuffer& command_buffer) noexcept {
    if (command_buffer.state() != CommandBuffer::State::Executable) return Result::InvalidState;
    ++submitted_frames_;
    return Result::Success;
}

const char* result_name(Result result) noexcept {
    switch (result) {
    case Result::Success: return "success";
    case Result::Unsupported: return "unsupported";
    case Result::InvalidArgument: return "invalid argument";
    case Result::OutOfMemory: return "out of memory";
    case Result::InvalidState: return "invalid state";
    }
    return "unknown";
}

bool backend_available(Backend backend) noexcept {
    return backend == Backend::Null;
}
} // namespace engine::rhi
