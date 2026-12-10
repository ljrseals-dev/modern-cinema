#pragma once

#include "engine/ecs/registry.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace engine::editor {
struct PanelState {
    std::string id;
    bool visible = true;
    float width = 320.0F;
    float height = 240.0F;
};

struct ProfileSample {
    std::string name;
    double milliseconds = 0.0;
    std::uint64_t calls = 0;
};

class Profiler {
public:
    void record(const std::string& name, double milliseconds);
    [[nodiscard]] const std::vector<ProfileSample>& samples() const noexcept { return samples_; }
    void clear() noexcept { samples_.clear(); }
private:
    std::vector<ProfileSample> samples_;
};

class Editor {
public:
    explicit Editor(engine::ecs::Registry& registry) : registry_(registry) {}
    [[nodiscard]] bool add_panel(PanelState panel);
    [[nodiscard]] bool set_panel_visible(const std::string& id, bool visible) noexcept;
    [[nodiscard]] const std::vector<PanelState>& panels() const noexcept { return panels_; }
    [[nodiscard]] bool select(engine::ecs::Entity entity) noexcept;
    void clear_selection() noexcept { selected_ = {}; }
    [[nodiscard]] engine::ecs::Entity selection() const noexcept { return selected_; }
    [[nodiscard]] bool selection_valid() const noexcept { return registry_.valid(selected_); }
    [[nodiscard]] Profiler& profiler() noexcept { return profiler_; }
private:
    engine::ecs::Registry& registry_;
    std::vector<PanelState> panels_;
    engine::ecs::Entity selected_{};
    Profiler profiler_;
};
} // namespace engine::editor
