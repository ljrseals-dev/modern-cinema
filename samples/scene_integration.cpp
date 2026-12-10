#include "engine/core/math.hpp"
#include "engine/ecs/registry.hpp"
#include "engine/ecs/transform.hpp"
#include "engine/editor/editor.hpp"
#include "engine/physics/physics.hpp"
#include "engine/renderer/renderer.hpp"
#include "engine/rhi/rhi.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>

namespace {
bool check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "SCENE_TEST_FAIL: " << message << '\n';
        return false;
    }
    return true;
}
bool finite_vec3(const engine::core::Vec3& value) {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}
} // namespace

int main() {
    using Clock = std::chrono::steady_clock;
    constexpr double fixed_dt = 1.0 / 60.0;
    constexpr std::uint32_t frame_limit = 120;

    std::unique_ptr<engine::rhi::Device> device;
    if (!check(engine::rhi::Device::create(
                   {engine::rhi::Backend::Null, false}, device) ==
                   engine::rhi::Result::Success,
               "Null RHI device creation")) return 1;

    engine::ecs::Registry registry;
    const auto root = registry.create();
    const auto child = registry.create();
    registry.emplace<engine::ecs::LocalTransform>(
        root, engine::ecs::LocalTransform{{0.0F, 0.0F, 0.0F}, {}, {1.0F, 1.0F, 1.0F}});
    registry.emplace<engine::ecs::LocalTransform>(
        child, engine::ecs::LocalTransform{{2.0F, 0.0F, 0.0F}, {}, {1.0F, 1.0F, 1.0F}});
    registry.emplace<engine::ecs::Hierarchy>(root, engine::ecs::Hierarchy{{}, child, {}, {}, 0});
    registry.emplace<engine::ecs::Hierarchy>(child, engine::ecs::Hierarchy{root, {}, {}, {}, 1});

    engine::editor::Editor editor(registry);
    if (!check(editor.add_panel({"Scene", true, 320.0F, 240.0F}) &&
                   editor.select(root) && editor.selection_valid(),
               "editor scene selection")) return 1;

    engine::physics::RigidBody body;
    engine::physics::SpatialIndex spatial_index;
    engine::renderer::Renderer renderer(*device);

    std::uint64_t simulation_steps = 0;
    std::uint64_t broadphase_hits = 0;
    std::uint64_t render_graph_passes = 0;
    std::size_t broadphase_visible_count = 0;
    std::uint32_t visible_instances = 0;
    std::uint32_t submitted_instances = 0;
    int graph_stage = 0;

    engine::renderer::RenderGraph graph;
    if (!check(graph.add_pass({"scene_update", {}, {"world"}, {}, [&] {
                   graph_stage = 1;
                   ++render_graph_passes;
               }}) &&
                   graph.add_pass({"visibility", {"world"}, {"visible"}, {"scene_update"}, [&] {
                       if (graph_stage == 1) {
                           graph_stage = 2;
                           visible_instances = static_cast<std::uint32_t>(broadphase_visible_count);
                       }
                       ++render_graph_passes;
                   }}) &&
                   graph.add_pass({"opaque", {"visible"}, {"color"}, {"visibility"}, [&] {
                       if (graph_stage == 2) {
                           graph_stage = 3;
                           submitted_instances = visible_instances;
                       }
                       ++render_graph_passes;
                   }}),
               "render graph pass registration")) return 1;

    std::string graph_error;
    if (!check(graph.compile(&graph_error), graph_error.c_str())) return 1;

    std::cout << "frame,dt_seconds,root_world_x,child_world_x,body_x,body_vx,"
                 "broadphase_hits,draw_instances,graph_passes,submitted_frames,"
                 "simulation_ms,render_ms\n";
    std::cout << std::fixed << std::setprecision(6);

    for (std::uint32_t frame = 1; frame <= frame_limit; ++frame) {
        const auto simulation_start = Clock::now();
        body.force = {1.0F, 0.0F, 0.0F};
        engine::physics::integrate(body, static_cast<float>(fixed_dt));
        ++simulation_steps;
        registry.get<engine::ecs::LocalTransform>(root).position = body.position;
        engine::ecs::propagate_transforms(registry);

        const engine::physics::SpatialItem scene_items[] = {
            {root.index(), {{body.position.x - 0.5F, -0.5F, -0.5F},
                            {body.position.x + 0.5F, 0.5F, 0.5F}}},
            {child.index(), {{20.0F, 20.0F, 20.0F}, {21.0F, 21.0F, 21.0F}}}
        };
        spatial_index.rebuild(scene_items);
        const engine::physics::Aabb probe{
            {body.position.x - 0.1F, -0.1F, -0.1F},
            {body.position.x + 0.1F, 0.1F, 0.1F}
        };
        const auto hits = spatial_index.query(probe);
        broadphase_hits += hits.size();
        broadphase_visible_count = hits.size();
        visible_instances = 0;
        submitted_instances = 0;

        const auto simulation_end = Clock::now();
        const auto render_start = simulation_end;
        graph_stage = 0;
        if (!check(graph.execute(&graph_error), graph_error.c_str()) ||
            !check(graph_stage == 3, "render graph dependency order")) return 1;
        if (!check(renderer.begin_frame() && renderer.draw(3, submitted_instances) &&
                       renderer.end_frame(),
                   "headless renderer frame submission")) return 1;

        const auto render_end = Clock::now();
        const auto& root_world = registry.get<engine::ecs::WorldTransform>(root).matrix;
        const auto& child_world = registry.get<engine::ecs::WorldTransform>(child).matrix;
        const double simulation_ms =
            std::chrono::duration<double, std::milli>(simulation_end - simulation_start).count();
        const double render_ms =
            std::chrono::duration<double, std::milli>(render_end - render_start).count();

        if (!check(std::fabs(root_world.m[12] - body.position.x) < 1.0e-4F,
                   "physics position drives root world transform") ||
            !check(std::fabs(child_world.m[12] - (body.position.x + 2.0F)) < 1.0e-4F,
                   "parent-child world transform propagation") ||
            !check(finite_vec3(body.position) && finite_vec3(body.velocity),
                   "physics state remains finite") ||
            !check(!hits.empty(), "scene broad-phase query finds the moving body") ||
            !check(submitted_instances == static_cast<std::uint32_t>(hits.size()),
                   "broad-phase visibility drives draw instance count") ||
            !check(renderer.frame_count() == frame && device->submitted_frames() == frame,
                   "renderer and RHI frame counters remain synchronized")) return 1;

        std::cout << frame << ',' << fixed_dt << ',' << root_world.m[12] << ','
                  << child_world.m[12] << ',' << body.position.x << ',' << body.velocity.x
                  << ',' << hits.size() << ',' << submitted_instances << ','
                  << render_graph_passes << ',' << device->submitted_frames() << ','
                  << simulation_ms << ',' << render_ms << '\n';
        editor.profiler().record("simulation", simulation_ms);
        editor.profiler().record("render", render_ms);
    }

    if (!check(simulation_steps == frame_limit &&
                   renderer.frame_count() == frame_limit &&
                   device->submitted_frames() == frame_limit &&
                   render_graph_passes == static_cast<std::uint64_t>(frame_limit) * 3 &&
                   broadphase_hits >= frame_limit &&
                   editor.profiler().samples().size() == 2,
               "final scene telemetry and subsystem counters")) return 1;

    std::cout << "SCENE_TEST_PASS frames=" << frame_limit
              << " simulation_steps=" << simulation_steps
              << " graph_pass_executions=" << render_graph_passes
              << " broadphase_hits=" << broadphase_hits
              << " submitted_frames=" << device->submitted_frames()
              << " telemetry=csv_stdout backend=Null(headless)\n";
    return 0;
}
