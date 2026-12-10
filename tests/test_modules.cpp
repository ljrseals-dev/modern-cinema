#include "engine/assets/assets.hpp"
#include "engine/core/job_system.hpp"
#include "engine/editor/editor.hpp"
#include "engine/physics/physics.hpp"
#include "engine/renderer/renderer.hpp"
#include "engine/rhi/rhi.hpp"

#include <atomic>
#include <cassert>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <memory>

int main() {
    std::unique_ptr<engine::rhi::Device> device;
    assert(engine::rhi::Device::create(
        {engine::rhi::Backend::Null, false}, device) == engine::rhi::Result::Success);
    std::unique_ptr<engine::rhi::Device> unavailable;
    assert(engine::rhi::Device::create(
        {engine::rhi::Backend::Vulkan, false}, unavailable) ==
        engine::rhi::Result::Unsupported);

    std::unique_ptr<engine::rhi::Buffer> buffer;
    assert(device->create_buffer(
        {16, engine::rhi::BufferUsage::Vertex, true}, buffer) ==
        engine::rhi::Result::Success);
    const std::byte payload[2]{std::byte{1}, std::byte{2}};
    assert(buffer->write(4, payload));
    assert(!buffer->write(15, payload));

    std::unique_ptr<engine::rhi::Swapchain> swapchain;
    assert(device->create_swapchain({640, 480}, swapchain) == engine::rhi::Result::Success);
    assert(swapchain->resize({0, 480}) == engine::rhi::Result::InvalidArgument);

    engine::renderer::Renderer renderer(*device);
    assert(renderer.begin_frame());
    assert(renderer.draw(3));
    assert(renderer.end_frame());
    assert(renderer.frame_count() == 1);

    engine::renderer::RenderGraph graph;
    int execution_order = 0;
    assert(graph.add_pass({"geometry", {}, {"color"}, {}, [&] {
        assert(execution_order == 0);
        execution_order = 1;
    }}));
    assert(graph.add_pass({"lighting", {"color"}, {}, {}, [&] {
        assert(execution_order == 1);
        execution_order = 2;
    }}));
    assert(graph.compile());
    assert(graph.execute());
    assert(execution_order == 2);

    engine::renderer::RenderGraph cyclic;
    assert(cyclic.add_pass({"first", {}, {}, {"second"}, {}}));
    assert(cyclic.add_pass({"second", {}, {}, {"first"}, {}}));
    assert(!cyclic.compile());

    const engine::physics::SpatialItem items[2]{
        {1, {{0, 0, 0}, {1, 1, 1}}},
        {2, {{5, 5, 5}, {6, 6, 6}}}
    };
    engine::physics::SpatialIndex spatial_index;
    spatial_index.rebuild(items);
    const auto hits = spatial_index.query({{0.5F, 0.5F, 0.5F}, {2, 2, 2}});
    assert(hits.size() == 1 && hits[0] == 1);
    const auto ray_hits = spatial_index.raycast({-1, 0.5F, 0.5F}, {1, 0, 0}, 10.0F);
    assert(ray_hits.size() == 1 && ray_hits[0] == 1);

    engine::physics::RigidBody body;
    body.force = {2, 0, 0};
    engine::physics::integrate(body, 0.5F);
    assert(body.position.x > 0.49F && body.position.x < 0.51F);

    engine::assets::MeshAsset mesh;
    mesh.vertices = {
        {{0, 0, 0}, {0, 1, 0}, {0, 0}},
        {{1, 0, 0}, {0, 1, 0}, {1, 0}},
        {{0, 1, 0}, {0, 1, 0}, {0, 1}}
    };
    mesh.indices = {0, 1, 2};
    const auto path = std::filesystem::temp_directory_path() / "engine_workspace_test.mesh";
    assert(engine::assets::AssetCompiler::write_mesh(path, mesh));
    engine::assets::MeshAsset loaded;
    assert(engine::assets::AssetCompiler::read_mesh(path, loaded));
    assert(loaded.vertices.size() == 3 && loaded.indices.size() == 3);
    std::filesystem::remove(path);

    engine::core::JobSystem jobs(2);
    std::atomic<int> sum{0};
    jobs.parallel_for(0, 100, [&](std::int64_t) { sum.fetch_add(1); }, 4);
    assert(sum.load() == 100);

    bool exception_seen = false;
    try {
        jobs.parallel_for(0, 20, [](std::int64_t index) {
            if (index == 7) throw 42;
        }, 2);
    } catch (int value) {
        exception_seen = value == 42;
    }
    assert(exception_seen);

    sum.store(0);
    jobs.parallel_for(0, 25, [&](std::int64_t) { sum.fetch_add(1); }, 1);
    assert(sum.load() == 25);

    engine::ecs::Registry registry;
    const auto entity = registry.create();
    engine::editor::Editor editor(registry);
    assert(editor.add_panel({"Hierarchy", true, 250, 400}));
    assert(editor.select(entity));
    assert(editor.selection_valid());
    editor.profiler().record("frame", 1.5);
    assert(editor.profiler().samples().size() == 1);

    std::cout << "All module tests passed.\n";
}
