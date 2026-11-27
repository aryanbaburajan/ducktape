/*
MIT License

Copyright (c) 2021 - 2026 Aryan Baburajan

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#include "components/joint.h"
#include "core/context.h"
#include "scene/scene_manager.h"

namespace dt {
void joint_system_t::tick(context_t *ctx, float dt) {
    auto &registry = ctx->scene_manager->scene;
    auto view = registry.view<transform_component, joint_component>();
    // Resolve each chain from its root. A cycle blocks the entire dependent chain.
    enum class state { visiting, resolved, cyclic };
    std::unordered_map<entt::entity, state> states;
    bool found_cycle = false;
    for (auto entity : view) {
        if (states.count(entity)) continue;
        std::vector<entt::entity> chain;
        auto current = entity;
        bool cycle = false;
        while (registry.valid(current) && registry.all_of<transform_component, joint_component>(current)) {
            auto found = states.find(current);
            if (found != states.end()) {
                cycle = found->second != state::resolved;
                found_cycle |= cycle;
                break;
            }
            states.emplace(current, state::visiting);
            chain.push_back(current);
            const auto parent = registry.get<joint_component>(current).target;
            if (!registry.valid(parent) || !registry.all_of<transform_component>(parent)) break;
            current = parent;
        }
        for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
            if (cycle) { states[*it] = state::cyclic; continue; }
            auto &transform = registry.get<transform_component>(*it);
            const auto &joint = registry.get<joint_component>(*it);
            if (registry.valid(joint.target) && registry.all_of<transform_component>(joint.target)) {
                const auto &parent = registry.get<transform_component>(joint.target);
                transform.position = parent.position + parent.rotation * (parent.scale * joint.offset.position);
                transform.rotation = parent.rotation * joint.offset.rotation;
                transform.scale = parent.scale * joint.offset.scale;
            }
            states[*it] = state::resolved;
        }
    }
    if (found_cycle && !warned_about_cycle) ERROR("Joint cycle detected; affected chains were not updated");
    warned_about_cycle = found_cycle;
}

void joint_system_t::inspector(context_t *ctx, float dt, entt::entity selected_entity) {
    auto view = ctx->scene_manager->scene.view<joint_component>();

    for (auto [entity, camera] : view.each()) {
        if (entity != selected_entity)
            continue;

        const bool header_open = ImGui::CollapsingHeader("Joint", ImGuiTreeNodeFlags_CompactArrow);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        bool remove_component = false;
        if (ImGui::BeginPopupContextItem()) {
            remove_component = ImGui::MenuItem("Remove Component");
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar();
        if (remove_component) { ctx->scene_manager->scene.remove<joint_component>(entity); return; }
        if (header_open) {
            // todo: some better way to render components (architectural haul)
        }
    }
}
} // namespace dt