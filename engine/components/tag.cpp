#include <utils/imgui.h>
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

#include "scene/scene_manager.h"
#include <imgui/imgui.h>

#include "components/tag.h"
#include "core/context.h"

namespace dt {

void tag_system_t::inspector(context_t *ctx, float dt, entt::entity selected_entity) {
    auto view = ctx->scene_manager->scene.view<tag_component>();

    for (auto [entity, tag] : view.each()) {
        if (entity != selected_entity)
            continue;

        const bool header_open = ImGui::CollapsingHeader("Tag", ImGuiTreeNodeFlags_CompactArrow);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        bool remove_component = false;
        if (ImGui::BeginPopupContextItem()) {
            remove_component = ImGui::MenuItem("Remove Component");
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar();
        if (remove_component) { ctx->scene_manager->scene.remove<tag_component>(entity); return; }
        if (header_open) {
            ImGui::PropertyLabel("name");
            ImGui::InputText("##name", &tag.name);
        }
    }
}
} // namespace dt