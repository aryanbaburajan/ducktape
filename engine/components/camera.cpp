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

#include "components/camera.h"
#include "components/first_person_controller.h"
#include "components/transform.h"
#include "scene/scene_manager.h"

namespace dt {
bool camera_component::valid_projection() const {
    return std::isfinite(field_of_view) && field_of_view > 0.f && field_of_view < 180.f &&
           std::isfinite(near_plane) && near_plane > 0.f && std::isfinite(far_plane) && far_plane > near_plane;
}

void camera_component::sanitize_projection() {
    field_of_view = std::isfinite(field_of_view) ? glm::clamp(field_of_view, 1.f, 179.f) : 75.f;
    near_plane = std::isfinite(near_plane) ? glm::clamp(near_plane, 0.001f, 10000000.f) : 0.1f;
    far_plane = std::isfinite(far_plane) ? glm::clamp(far_plane, near_plane + 1.f, 100000000.f) : std::max(1000.f, near_plane + 1.f);
}

void camera_component::update_projection_view_matrix(const glm::ivec2 &window_size) {
    if (!shared_transform) return;
    sanitize_projection();
    view = glm::lookAtLH(shared_transform->position, shared_transform->position + shared_transform->forward(), shared_transform->up());

    if (window_size.x <= 0 || window_size.y <= 0) return;
    float aspect = (float)window_size.x / (float)window_size.y;
    if (is_orthographic)
        projection = glm::orthoLH(-aspect, aspect, -1.f, 1.f, near_plane, far_plane);
    else
        projection = glm::perspectiveLH(glm::radians(field_of_view), aspect, near_plane, far_plane);
}

void camera_system_t::init(context_t *ctx) {
    auto scene_view = ctx->scene_manager->scene.view<camera_component>();

    for (auto [entity, camera] : scene_view.each()) {
        camera.shared_transform = &ctx->scene_manager->scene.get_or_emplace<transform_component>(entity);
        camera.render_target_window = ctx->window->handle;
    }
}

void camera_system_t::tick(context_t *ctx, float dt) {

    auto scene_view = ctx->scene_manager->scene.view<camera_component>();

    for (auto [entity, camera] : scene_view.each()) {
        camera.shared_transform = &ctx->scene_manager->scene.get_or_emplace<transform_component>(entity);
        if (!camera.render_target_window) camera.render_target_window = ctx->window->handle;
        camera.update_projection_view_matrix(ctx->window->size); // todo: avoid this heavy operation. without this, the camera doesn't reflect changes in the transform.
    }
}

void camera_system_t::inspector(context_t *ctx, float dt, entt::entity selected_entity) {
    auto view = ctx->scene_manager->scene.view<camera_component>();

    for (auto [entity, camera] : view.each()) {
        if (entity != selected_entity)
            continue;

        const bool header_open = ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_CompactArrow);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        bool remove_component = false;
        if (ImGui::BeginPopupContextItem()) {
            remove_component = ImGui::MenuItem("Remove Component");
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar();
        if (remove_component) { ctx->scene_manager->scene.remove<camera_component>(entity); return; }
        if (header_open) {
            bool camera_needs_update = false;

            ImGui::PropertyLabel("background");
            camera_needs_update |= ImGui::ColorEdit4("##background", &camera.background_color.x);
            ImGui::PropertyLabel("skybox");
            ImGui::Checkbox("##skybox enabled", &camera.skybox_enabled);
            if (camera.skybox_enabled) {
                ImGui::TextDisabled("Cubemap paths relative to assets:");
                const char *face_names[] = {"Right (+X)", "Left (-X)", "Top (+Y)", "Bottom (-Y)", "Front (+Z)", "Back (-Z)"};
                for (int i = 0; i < 6; ++i) {
                    ImGui::PushID(i);
                    ImGui::PropertyLabel(face_names[i]);
                    ImGui::SetNextItemWidth(-1.f);
                    ImGui::InputText("##skybox face", &camera.skybox_faces[i]);
                    ImGui::PopID();
                }
                if (!camera.skybox_error.empty()) ImGui::TextWrapped("%s", camera.skybox_error.c_str());
            }
            ImGui::PropertyLabel("is orthographic");
            camera_needs_update |= ImGui::Checkbox("##is orthographic", &camera.is_orthographic);
            ImGui::PropertyLabel("field of view");
            camera_needs_update |= ImGui::DragFloat("##field of view", &camera.field_of_view, 1.f, 0.f, 180.f);
            ImGui::PropertyLabel("near plane");
            camera_needs_update |= ImGui::DragFloat("##near plane", &camera.near_plane);
            ImGui::PropertyLabel("far plane");
            camera_needs_update |= ImGui::DragFloat("##far plane", &camera.far_plane);

            if (camera_needs_update) {
                camera.sanitize_projection();
                camera.update_projection_view_matrix(ctx->window->size);
            }
        }
    }
}
} // namespace dt
