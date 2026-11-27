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

#include "components/first_person_controller.h"
#include "components/camera.h"
#include "components/transform.h"
#include "components/tag.h"
#include "scene/scene_manager.h"
#include "utils/math.h"
#ifdef DT_EDITOR
#include "editor.h"
#endif

namespace dt {
void first_person_controller_component::move(const glm::vec3 input, const float speed, transform_component &transform) {
    glm::vec3 forward = transform.forward();
    forward.y = 0.f;
    if (glm::length(forward) < 1e-5f) return;
    forward = glm::normalize(forward);
    const glm::vec3 right(forward.z, 0.f, -forward.x);
    glm::vec3 direction = input.x * right + input.y * glm::vec3(0.f, 1.f, 0.f) + input.z * forward;
    if (glm::dot(direction, direction) > 1.f) direction = glm::normalize(direction);
    transform.position += direction * speed;
}

void first_person_controller_component::look(const glm::vec2 input, const float sensitivity, transform_component &head_transform, transform_component &body_transform) {
    float mouse_x = input.x * sensitivity;
    float mouse_y = input.y * sensitivity;

    glm::quat yaw = glm::angleAxis(glm::radians(mouse_x), glm::vec3(0.f, 1.f, 0.f));
    float current_pitch = std::asin(glm::clamp(-head_transform.forward().y, -1.f, 1.f));
    float new_pitch = glm::clamp(current_pitch + glm::radians(-mouse_y), glm::radians(-89.f), glm::radians(89.f));
    glm::quat pitch = glm::angleAxis(new_pitch - current_pitch, glm::vec3(1.f, 0.f, 0.f));

    body_transform.rotation = glm::normalize(yaw * body_transform.rotation);
    if (&head_transform != &body_transform)
        head_transform.rotation = glm::normalize(yaw * head_transform.rotation);
    head_transform.rotation = glm::normalize(head_transform.rotation * pitch);
}

void first_person_controller_system_t::init(context_t *ctx) {
    auto view = ctx->scene_manager->scene.view<first_person_controller_component>();
    mouse_was_captured = false;
    if (view.begin() != view.end()) ctx->capture_mouse_on_runtime_start = true;
    for (auto [entity, first_person_controller] : view.each()) {
        auto &transform = ctx->scene_manager->scene.get_or_emplace<transform_component>(entity);
        if (first_person_controller.camera_entity == entt::null) {
            auto &camera = ctx->scene_manager->scene.get_or_emplace<camera_component>(entity);
            camera.shared_transform = &transform;
            camera.render_target_window = ctx->window->handle;
        }
    }
}

void first_person_controller_system_t::tick(context_t *ctx, float dt) {
    bool captured = glfwGetWindowAttrib(ctx->window->handle, GLFW_FOCUSED) &&
                    glfwGetInputMode(ctx->window->handle, GLFW_CURSOR) == GLFW_CURSOR_DISABLED;
#ifdef DT_EDITOR
    if (ctx->editor && !ctx->editor->game_view_visible) captured = false;
#endif
    const bool just_captured = captured && !mouse_was_captured;
    mouse_was_captured = captured;
    if (!captured) return;
    auto &registry = ctx->scene_manager->scene;
    auto view = registry.view<first_person_controller_component, transform_component>();
    for (auto [entity, first_person_controller, transform] : view.each()) {
        auto camera_entity = first_person_controller.camera_entity == entt::null ? entity : first_person_controller.camera_entity;
        if (!registry.valid(camera_entity) || !registry.all_of<camera_component, transform_component>(camera_entity)) continue;
        auto &camera = registry.get<camera_component>(camera_entity);
        auto body = first_person_controller.body_entity == entt::null ? entity : first_person_controller.body_entity;
        auto head = first_person_controller.head_entity == entt::null ? camera_entity : first_person_controller.head_entity;
        if (!registry.valid(head) || !registry.valid(body) || !registry.all_of<transform_component>(head) || !registry.all_of<transform_component>(body)) continue;
        auto &body_transform = registry.get<transform_component>(body);
        auto &head_transform = registry.get<transform_component>(head);
        auto &camera_transform = registry.get<transform_component>(camera_entity);
        glm::vec3 move_input = {ctx->input_manager->is_key_down(KEY_A) * -1.0 + ctx->input_manager->is_key_down(KEY_D) * 1.f,
                                first_person_controller.can_fly ? (ctx->input_manager->is_key_down(KEY_LEFT_CONTROL) * -1.0 + ctx->input_manager->is_key_down(KEY_LEFT_SHIFT) * 1.f) : 0.f,
                                ctx->input_manager->is_key_down(KEY_S) * -1.0 + ctx->input_manager->is_key_down(KEY_W) * 1.f};
        const glm::vec3 previous_position = body_transform.position;
        first_person_controller_component::move(move_input, first_person_controller.speed * dt, body_transform);
        const glm::vec3 displacement = body_transform.position - previous_position;
        if (&head_transform != &body_transform) head_transform.position += displacement;
        if (&camera_transform != &body_transform && &camera_transform != &head_transform) camera_transform.position += displacement;
        glm::vec2 look_input = just_captured ? glm::vec2(0.f) : ctx->input_manager->get_mouse_delta();
        const glm::quat previous_head_rotation = head_transform.rotation;
        const glm::quat previous_camera_rotation = camera_transform.rotation;
        first_person_controller_component::look(look_input, first_person_controller.sensitivity, head_transform, body_transform);
        if (&camera_transform != &head_transform)
            camera_transform.rotation = glm::normalize(head_transform.rotation * glm::inverse(previous_head_rotation) * previous_camera_rotation);
        camera.shared_transform = &camera_transform;
        camera.update_projection_view_matrix(ctx->window->size);
    }
}

void first_person_controller_system_t::inspector(context_t *ctx, float dt, entt::entity selected_entity) {
    auto view = ctx->scene_manager->scene.view<first_person_controller_component>();

    for (auto [entity, first_person_controller] : view.each()) {
        if (entity != selected_entity)
            continue;

        const bool header_open = ImGui::CollapsingHeader("First Person Controller", ImGuiTreeNodeFlags_CompactArrow);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        bool remove_component = false;
        if (ImGui::BeginPopupContextItem()) {
            remove_component = ImGui::MenuItem("Remove Component");
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar();
        if (remove_component) { ctx->scene_manager->scene.remove<first_person_controller_component>(entity); return; }
        if (header_open) {
            auto &scene = ctx->scene_manager->scene;
            const auto camera_entity = first_person_controller.camera_entity == entt::null ? entity : first_person_controller.camera_entity;
            const bool valid_camera = scene.valid(camera_entity) && scene.all_of<camera_component, transform_component>(camera_entity);
            std::string camera_label = "Select a camera";
            if (valid_camera) {
                const auto *tag = scene.try_get<tag_component>(camera_entity);
                camera_label = tag && !tag->name.empty() ? tag->name : "Entity " + std::to_string((ENTT_ID_TYPE)camera_entity);
                if (camera_entity == entity) camera_label += " (self)";
            }
            ImGui::PropertyLabel("camera");
            ImGui::SetNextItemWidth(-1);
            if (ImGui::BeginCombo("##controller camera", camera_label.c_str())) {
                for (auto candidate : scene.view<camera_component, transform_component>()) {
                    const auto *tag = scene.try_get<tag_component>(candidate);
                    std::string label = tag && !tag->name.empty() ? tag->name : "Entity " + std::to_string((ENTT_ID_TYPE)candidate);
                    if (candidate == entity) label += " (self)";
                    label += "##" + std::to_string((ENTT_ID_TYPE)candidate);
                    if (ImGui::Selectable(label.c_str(), valid_camera && candidate == camera_entity)) {
                        first_person_controller.camera_entity = candidate == entity ? entt::null : candidate;
                        first_person_controller.head_entity = entt::null;
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SeparatorText("Movement");
            ImGui::PropertyLabel("speed");
            ImGui::DragFloat("##speed", &first_person_controller.speed, 0.1f, 0.f, 1000.f);
            ImGui::PropertyLabel("can fly");
            ImGui::Checkbox("##can fly", &first_person_controller.can_fly);
            ImGui::SeparatorText("Look");
            ImGui::PropertyLabel("sensitivity");
            ImGui::DragFloat("##sensitivity", &first_person_controller.sensitivity, 0.01f, 0.f, 10.f);
        }
    }
}
} // namespace dt
