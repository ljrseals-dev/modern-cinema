#include "engine/editor/editor.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace engine::editor {
void Profiler::record(const std::string& name, double milliseconds) {
    if (name.empty() || !std::isfinite(milliseconds) || milliseconds < 0.0) return;
    auto it = std::find_if(samples_.begin(), samples_.end(),
        [&](const auto& sample) { return sample.name == name; });
    if (it == samples_.end()) {
        samples_.push_back({name, milliseconds, 1});
    } else {
        it->milliseconds += milliseconds;
        ++it->calls;
    }
}

bool Editor::add_panel(PanelState panel) {
    if (panel.id.empty() || !std::isfinite(panel.width) || !std::isfinite(panel.height) ||
        panel.width <= 0.0F || panel.height <= 0.0F ||
        std::any_of(panels_.begin(), panels_.end(),
            [&](const auto& existing) { return existing.id == panel.id; })) {
        return false;
    }
    panels_.push_back(std::move(panel));
    return true;
}

bool Editor::set_panel_visible(const std::string& id, bool visible) noexcept {
    const auto it = std::find_if(panels_.begin(), panels_.end(),
        [&](const auto& panel) { return panel.id == id; });
    if (it == panels_.end()) return false;
    it->visible = visible;
    return true;
}

bool Editor::select(engine::ecs::Entity entity) noexcept {
    if (!registry_.valid(entity)) return false;
    selected_ = entity;
    return true;
}
} // namespace engine::editor
