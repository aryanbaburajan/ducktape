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

#include "components/tag.h"
#include "components/transform.h"
#include "components/camera.h"
#include "components/first_person_controller.h"
#include "components/joint.h"
#include "components/model_renderer.h"
#include "components/sprite_renderer.h"
#include "panels/panel_base.h"
#include "scene/scene_manager.h"

namespace dt {
class hierarchy_panel : public panel_base {
  public:
    const char *name() const override { return "Outline"; }
    entt::entity selected_entity = entt::null;

    void start(context_t *ctx) override {
        scene_manager = ctx->scene_manager;
    }

    void draw(context_t *ctx, float dt) override {
        if (!is_open) return;
        ImGui::Begin("Outline###Hierarchy", &is_open);

        if (selected_entity != entt::null && !scene_manager->scene.valid(selected_entity)) selected_entity = entt::null;
        const float button_size = ImGui::GetFrameHeight();
        // Selectable rows extend half an item spacing beyond their cursor position.
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() - ImGui::GetStyle().ItemSpacing.x * 0.5f);
        ImGui::SetNextItemWidth(ImMax(1.0f, ImGui::GetContentRegionAvail().x - button_size - ImGui::GetStyle().ItemSpacing.x));
        if (ImGui::InputTextWithHint("##HierarchySearch", "Search entities", search_filter.InputBuf, IM_ARRAYSIZE(search_filter.InputBuf)))
            search_filter.Build();
        ImGui::SameLine();
        if (ImGui::Button("+##CreateEntity", ImVec2(button_size, button_size))) {
            selected_entity = scene_manager->scene.create();
            scene_manager->scene.emplace<tag_component>(selected_entity).name = "Entity";
            scene_manager->scene.emplace<transform_component>(selected_entity);
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Create entity");
        const float entity_list_y = ImGui::GetItemRectMax().y + ImGui::GetStyle().WindowPadding.y;
        bool first_entity = true;
        entt::entity entity_to_delete = entt::null;
        entt::entity entity_to_duplicate = entt::null;
        for (auto entity : scene_manager->scene.view<entt::entity>()) {
            std::string label;

            auto *tag = scene_manager->scene.try_get<tag_component>(entity);

            if (tag != nullptr)
                label = tag->name;
            else
                label = "entity " + std::to_string((ENTT_ID_TYPE)entity);

            if (!search_filter.PassFilter(label.c_str())) continue;
            if (first_entity) {
                ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, entity_list_y));
                first_entity = false;
            }
            const bool selected = selected_entity == entity;
            const ImVec4 blue = ImGui::GetStyleColorVec4(ImGuiCol_HeaderHovered);
            const ImVec4 gray = ImGui::GetStyleColorVec4(ImGuiCol_ScrollbarGrabHovered);
            ImGui::PushStyleColor(ImGuiCol_Header, blue);
            ImGui::PushStyleColor(ImGuiCol_HeaderHovered, selected ? blue : gray);
            ImGui::PushStyleColor(ImGuiCol_HeaderActive, blue);
            const bool clicked = ImGui::Selectable((label + "##" + std::to_string((ENTT_ID_TYPE)entity)).c_str(), selected);
            ImGui::PopStyleColor(3);
            if (clicked)
                selected_entity = entity;
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
                selected_entity = entity;
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
            if (ImGui::BeginPopupContextItem()) {
                if (ImGui::MenuItem("Duplicate"))
                    entity_to_duplicate = entity;
                if (ImGui::MenuItem("Delete entity"))
                    entity_to_delete = entity;
                ImGui::EndPopup();
            }
            ImGui::PopStyleVar();
        }
        if (scene_manager->scene.valid(entity_to_delete)) {
            scene_manager->destroy_entity(entity_to_delete);
            if (selected_entity == entity_to_delete) selected_entity = entt::null;
        }
        if (scene_manager->scene.valid(entity_to_duplicate))
            selected_entity = duplicate_entity(ctx, entity_to_duplicate);

        // // entity control
        // if (ImGui::Button("create entity", ImVec2(ImGui::GetWindowSize().x, 0.0f)))
        //     selected_entity = scene_manager->active_scene.create_entity();
        // if (ImGui::Button("destroy entity", ImVec2(ImGui::GetWindowSize().x, 0.0f)))
        //     scene_manager->active_scene.destroy_entity(selected_entity);

        // // entity list
        // for (entt::entity entity : scene_manager->active_scene.get_entities()) {
        // }

        ImGui::End();
    }

  private:
    entt::entity duplicate_entity(context_t *ctx, entt::entity source) {
        auto &scene = scene_manager->scene;
        const auto *tag = scene.try_get<tag_component>(source);
        const std::string base = (tag && !tag->name.empty() ? tag->name : "Entity") + std::string(" Copy");
        std::string name = base;
        int suffix = 2;
        auto name_exists = [&](const std::string &candidate) {
            for (const auto [entity, existing] : scene.view<tag_component>().each())
                if (existing.name == candidate) return true;
            return false;
        };
        while (name_exists(name)) name = base + " " + std::to_string(suffix++);
        const entt::entity duplicate = scene.create();
        scene.emplace<tag_component>(duplicate).name = name;
        if (auto *transform = scene.try_get<transform_component>(source))
            scene.emplace<transform_component>(duplicate, *transform);
        if (auto *source_camera = scene.try_get<camera_component>(source)) {
            auto &camera = scene.emplace<camera_component>(duplicate);
            camera.field_of_view = source_camera->field_of_view;
            camera.near_plane = source_camera->near_plane;
            camera.far_plane = source_camera->far_plane;
            camera.is_orthographic = source_camera->is_orthographic;
            camera.background_color = source_camera->background_color;
            camera.skybox_enabled = source_camera->skybox_enabled;
            camera.skybox_faces = source_camera->skybox_faces;
            camera.skybox_enabled = source_camera->skybox_enabled;
            camera.skybox_faces = source_camera->skybox_faces;
            camera.fbo = camera.rbo = camera.render_texture = 0;
            camera.shared_transform = &scene.get_or_emplace<transform_component>(duplicate);
            camera.render_target_window = ctx->window->handle;
            camera.update_projection_view_matrix(ctx->window->size);
        }
        if (auto *controller = scene.try_get<first_person_controller_component>(source)) {
            auto &copy = scene.emplace<first_person_controller_component>(duplicate, *controller);
            if (copy.camera_entity == source) copy.camera_entity = duplicate;
            if (copy.head_entity == source) copy.head_entity = duplicate;
            if (copy.body_entity == source) copy.body_entity = duplicate;
        }
        if (auto *joint = scene.try_get<joint_component>(source)) {
            auto &copy = scene.emplace<joint_component>(duplicate, *joint);
            if (copy.target == source) copy.target = duplicate;
        }
        if (auto *model = scene.try_get<model_renderer_component>(source))
            scene.emplace<model_renderer_component>(duplicate, *model);
        if (auto *sprite = scene.try_get<sprite_renderer_component>(source))
            scene.emplace<sprite_renderer_component>(duplicate, *sprite);
        scene_manager->duplicate_registered_components(source, duplicate);
        return duplicate;
    }
    scene_manager_t *scene_manager;
    ImGuiTextFilter search_filter;

    friend class inspector_panel;
};
} // namespace dt
