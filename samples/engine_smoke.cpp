#include "engine/renderer/renderer.hpp"
#include "engine/rhi/rhi.hpp"

#include <iostream>
#include <memory>

int main() {
    std::unique_ptr<engine::rhi::Device> device;
    const auto result = engine::rhi::Device::create(
        {engine::rhi::Backend::Null, false}, device);
    if (result != engine::rhi::Result::Success) return 1;

    engine::renderer::Renderer renderer(*device);
    if (!renderer.begin_frame() || !renderer.draw(3) || !renderer.end_frame()) return 2;

    std::cout << "Engine headless frame submitted: "
              << device->submitted_frames() << '\n';
    return 0;
}
