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

#pragma once

#include "editor.h"
#include "components/model_renderer.h"
#include "components/camera.h"
#include "components/first_person_controller.h"
#include "components/joint.h"
#include "components/sprite_renderer.h"
#include "components/tag.h"
#include "components/transform.h"
#include "panels/hierarchy_panel.h"
#include "panels/panel_base.h"

namespace dt {
class inspector_panel : public panel_base {
  public:
    const char *name() const override { return "Inspector"; }
    void start(context_t *ctx) override {
        hierarchy = ctx->editor->get_panel<hierarchy_panel>();
    }

    void draw(context_t *ctx, float dt) override {
        if (!is_open) return;
        ImGui::Begin("Inspector", &is_open);

        auto entity = hierarchy->selected_entity;
        auto &scene = ctx->scene_manager->scene;
        if (scene.valid(entity)) {
            const auto *tag = scene.try_get<tag_component>(entity);
            const std::string title = tag && !tag->name.empty() ? tag->name : "Entity " + std::to_string((ENTT_ID_TYPE)entity);
            const float offset = ImMax(0.f, (ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(title.c_str()).x) * 0.5f);
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + offset);
            ImGui::TextUnformatted(title.c_str());
        }
        ctx->scene_manager->invoke_all(ctx->scene_manager->systems.inspector, stage_t::editor, ctx, dt, hierarchy->selected_entity);

        if (scene.valid(entity)) {
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.f));
            ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.5f, 0.5f));
            if (ImGui::Button("Add Component", ImVec2(-1.f, 0.f))) ImGui::OpenPopup("Add Component");
            ImGui::PopStyleVar(2);
        }
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        if (scene.valid(entity) && ImGui::BeginPopup("Add Component")) {
            if (ImGui::MenuItem("Tag", nullptr, false, !scene.all_of<tag_component>(entity))) scene.emplace<tag_component>(entity);
            if (ImGui::MenuItem("Transform", nullptr, false, !scene.all_of<transform_component>(entity))) scene.emplace<transform_component>(entity);
            if (ImGui::MenuItem("Camera", nullptr, false, !scene.all_of<camera_component>(entity))) {
                auto &camera = scene.emplace<camera_component>(entity);
                camera.shared_transform = &scene.get_or_emplace<transform_component>(entity);
                camera.render_target_window = ctx->window->handle;
                camera.update_projection_view_matrix(ctx->window->size);
            }
            if (ImGui::MenuItem("First Person Controller", nullptr, false, !scene.all_of<first_person_controller_component>(entity))) {
                std::ignore = scene.get_or_emplace<transform_component>(entity);
                scene.emplace<first_person_controller_component>(entity);
            }
            if (ImGui::MenuItem("Joint", nullptr, false, !scene.all_of<joint_component>(entity))) {
                std::ignore = scene.get_or_emplace<transform_component>(entity);
                scene.emplace<joint_component>(entity);
            }
            if (ImGui::MenuItem("Sprite Renderer", nullptr, false, !scene.all_of<sprite_renderer_component>(entity))) {
                std::ignore = scene.get_or_emplace<transform_component>(entity);
                scene.emplace<sprite_renderer_component>(entity);
            }
            if (ImGui::MenuItem("Model Renderer", nullptr, false, !scene.all_of<model_renderer_component>(entity))) {
                std::ignore = scene.get_or_emplace<transform_component>(entity);
                scene.emplace<model_renderer_component>(entity);
            }
            ctx->scene_manager->invoke_all(ctx->scene_manager->systems.component_menu, stage_t::editor, ctx, dt, entity);
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar();

        ImGui::End();
    }

  private:
    hierarchy_panel *hierarchy;
};
} // namespace dt
