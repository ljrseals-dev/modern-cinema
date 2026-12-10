#include "engine/renderer/renderer.hpp"

#include <algorithm>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace engine::renderer {
using engine::rhi::Result;

engine::core::Mat4 Camera::view() const noexcept {
    return engine::core::Mat4::look_at(position, target, up);
}

engine::core::Mat4 Camera::projection(float aspect) const noexcept {
    return engine::core::Mat4::perspective(vertical_fov, aspect, near_plane, far_plane);
}

bool RenderGraph::add_pass(RenderPass pass) {
    if (pass.name.empty() ||
        std::any_of(passes_.begin(), passes_.end(),
            [&](const auto& existing) { return existing.name == pass.name; })) {
        return false;
    }
    passes_.push_back(std::move(pass));
    order_.clear();
    return true;
}

bool RenderGraph::compile(std::string* error) {
    order_.clear();
    const auto fail = [error](const char* message) {
        if (error != nullptr) *error = message;
        return false;
    };

    std::unordered_map<std::string, std::size_t> ids;
    for (std::size_t i = 0; i < passes_.size(); ++i) ids.emplace(passes_[i].name, i);

    std::vector<std::unordered_set<std::size_t>> edges(passes_.size());
    std::vector<std::size_t> indegree(passes_.size(), 0);
    const auto add_edge = [&](std::size_t from, std::size_t to) {
        if (from != to && edges[from].insert(to).second) ++indegree[to];
    };

    for (std::size_t i = 0; i < passes_.size(); ++i) {
        for (const auto& dependency : passes_[i].after) {
            const auto it = ids.find(dependency);
            if (it == ids.end() || it->second == i) {
                if (error != nullptr) *error = "unknown or self dependency: " + dependency;
                return false;
            }
            add_edge(it->second, i);
        }
    }

    struct ResourceHistory {
        std::size_t writer = static_cast<std::size_t>(-1);
        std::vector<std::size_t> readers;
    };
    std::unordered_map<std::string, ResourceHistory> resources;
    for (std::size_t i = 0; i < passes_.size(); ++i) {
        for (const auto& resource : passes_[i].reads) {
            if (resource.empty()) return fail("empty resource name in read declaration");
            auto& history = resources[resource];
            if (history.writer != static_cast<std::size_t>(-1)) add_edge(history.writer, i);
            history.readers.push_back(i);
        }
        for (const auto& resource : passes_[i].writes) {
            if (resource.empty()) return fail("empty resource name in write declaration");
            auto& history = resources[resource];
            if (history.writer != static_cast<std::size_t>(-1)) add_edge(history.writer, i);
            for (const auto reader : history.readers) add_edge(reader, i);
            history.readers.clear();
            history.writer = i;
        }
    }

    std::queue<std::size_t> ready;
    for (std::size_t i = 0; i < indegree.size(); ++i) {
        if (indegree[i] == 0) ready.push(i);
    }
    while (!ready.empty()) {
        const auto current = ready.front();
        ready.pop();
        order_.push_back(current);
        for (const auto next : edges[current]) {
            if (--indegree[next] == 0) ready.push(next);
        }
    }
    if (order_.size() != passes_.size()) {
        order_.clear();
        return fail("render graph contains a dependency cycle");
    }
    return true;
}

bool RenderGraph::execute(std::string* error) const {
    if (order_.size() != passes_.size()) {
        if (error != nullptr) *error = "render graph has not been compiled";
        return false;
    }
    try {
        for (const auto index : order_) {
            if (passes_[index].execute) passes_[index].execute();
        }
    } catch (...) {
        if (error != nullptr) *error = "render pass callback threw an exception";
        return false;
    }
    return true;
}

bool Renderer::begin_frame() noexcept {
    if (recording_) return false;
    commands_.reset();
    recording_ = commands_.begin() == Result::Success;
    return recording_;
}

bool Renderer::draw(std::uint32_t vertex_count, std::uint32_t instances) noexcept {
    if (!recording_) return false;
    return commands_.draw({vertex_count, instances, 0, 0}) == Result::Success;
}

bool Renderer::end_frame() noexcept {
    if (!recording_) return false;
    recording_ = false;
    if (commands_.end() != Result::Success || device_.submit(commands_) != Result::Success) {
        return false;
    }
    ++frame_count_;
    return true;
}
} // namespace engine::renderer
